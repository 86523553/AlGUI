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

struct RadioState {
    uint32_t magic = 0;
    int32_t  checked = 0;
    int32_t  group = 0;          ///< 0 = 不分组（按直接父容器成组）；非 0 = 同号即同组
    algui_radio_change_fn on_change = nullptr;
    void*    change_user = nullptr;
};

constexpr uint32_t kRadioMagic = 0x52414449u;   // 'RADI'
constexpr alg_color kRadioTextDim = {160, 166, 176, 255};   ///< 禁用时的文字（灰得出来）

/// 这一颗是不是 radio（不认识的控件一律忽略 —— 组里混进别的控件不该崩）
RadioState* radio_state_of(alg_widget w) {
    return w != 0 ? static_cast<RadioState*>(state_of(w, kRadioMagic)) : 0;
}

// 取消同组其他按钮的选中状态时不重复通知。
void radio_clear_one(alg_widget w) {
    if (RadioState* rs = radio_state_of(w)) {
        if (rs->checked) {
            rs->checked = 0;
            alg_widget_invalidate(w);
        }
    }
}

/// 收集"与 self 同组"的其它 radio（不含 self）。
/// group == 0 → 直接兄弟里组号也为 0 的（WinForms 的边界就是直接父）；
/// group != 0 → 整棵窗口树里同号的（radio 数量少，只在切换/键盘时走一次）。
void radio_collect_group(alg_widget w, alg_widget self, int32_t group,
                         std::vector<alg_widget>& out) {
    if (w == 0 || w == self) return;
    RadioState* rs = radio_state_of(w);
    if (rs != nullptr && rs->group == group) out.push_back(w);
    const int32_t n = alg_widget_child_count(w);
    for (int32_t i = 0; i < n; ++i) radio_collect_group(alg_widget_child_at(w, i), self, group, out);
}

void radio_group_members(alg_widget self, RadioState& s, std::vector<alg_widget>& out) {
    out.clear();
    if (s.group == 0) {
        alg_widget parent = alg_widget_parent(self);
        if (parent == 0) return;
        const int32_t n = alg_widget_child_count(parent);
        for (int32_t i = 0; i < n; ++i) {
            alg_widget child = alg_widget_child_at(parent, i);
            if (child == 0 || child == self) continue;
            RadioState* rs = radio_state_of(child);
            if (rs != nullptr && rs->group == 0) out.push_back(child);
        }
        return;
    }
    alg_window win = alg_widget_window(self);
    if (win == 0) return;
    radio_collect_group(alg_window_root(win), self, s.group, out);
}

/// 选中前先清除同组的其他选项，确保组内最多选中一项。
/// fire = 用户操作（发回调）；程序化设置传 false。
void radio_apply(alg_widget self, RadioState& s, int32_t checked, bool fire) {
    const int32_t before = s.checked;
    if (checked) {
        std::vector<alg_widget> others;
        radio_group_members(self, s, others);
        for (alg_widget other : others) radio_clear_one(other);
    }
    s.checked = checked ? 1 : 0;
    if (s.checked != before) {
        alg_widget_invalidate(self);
        if (fire && s.on_change != nullptr) s.on_change(self, s.checked, s.change_user);
    }
}

// 跳过不可用的按钮，到达组边界后回绕。
alg_widget radio_step(alg_widget self, RadioState& s, int32_t dir) {
    std::vector<alg_widget> ordered;
    if (s.group == 0) {
        alg_widget parent = alg_widget_parent(self);
        const int32_t n = parent != 0 ? alg_widget_child_count(parent) : 0;
        for (int32_t i = 0; i < n; ++i) {
            alg_widget child = alg_widget_child_at(parent, i);
            RadioState* rs = radio_state_of(child);
            if (rs != nullptr && rs->group == 0) ordered.push_back(child);
        }
    } else {
        alg_window win = alg_widget_window(self);
        // self 传 nullptr = "连自己一起收"，收进来的顺序就是树序（跨父容器时用它当顺序）
        if (win != 0) radio_collect_group(alg_window_root(win), 0, s.group, ordered);
    }
    const int32_t n = static_cast<int32_t>(ordered.size());
    if (n <= 1) return 0;                       // 组里就我一颗
    int32_t me = -1;
    for (int32_t i = 0; i < n; ++i) {
        if (ordered[static_cast<size_t>(i)] == self) { me = i; break; }
    }
    if (me < 0) return 0;
    for (int32_t k = 1; k <= n; ++k) {
        int32_t idx = me + dir * k;
        idx %= n;
        if (idx < 0) idx += n;
        alg_widget cand = ordered[static_cast<size_t>(idx)];
        if (cand == self) continue;
        if (alg_widget_get_state(cand) == ALG_STATE_DISABLED) continue;
        return cand;
    }
    return 0;
}

int32_t ALG_CALL radio_proc(alg_widget self, int32_t event,
                            const alg_widget_event_info* info, void* /*user*/) {
    auto raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* fresh = new (raw) RadioState();
        fresh->magic = kRadioMagic;
        return 1;
    }
    auto* s = static_cast<RadioState*>(raw);
    if (event == ALG_WE_DESTROY) {
        if (s->magic == kRadioMagic) s->~RadioState();
        return 0;
    }
    if (s->magic != kRadioMagic) return 0;

    switch (event) {
        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const float pad = style_num(self, ALG_STYLE_PADDING_X, 4.0f);
            const float wanted = style_num(self, ALGUI_STYLE_INDICATOR_SIZE, 0.0f);
            float side = wanted > 0.0f ? wanted : body.h - pad * 2.0f;
            if (side > 20.0f) side = 20.0f;
            if (side < 8.0f) side = 8.0f;
            const bool on_right = style_on(self, ALGUI_STYLE_CHECK_SIDE, false);
            alg_rect box{};
            box.w = side;
            box.h = side;
            box.x = on_right ? body.x + body.w - pad - side : body.x + pad;
            box.y = body.y + (body.h - side) * 0.5f;

            const int32_t state = edit_slot(self);
            const int32_t slot = s->checked && state != ALG_STATE_DISABLED ? ALG_STATE_CHECKED : state;
            const float bw = style_num(self, ALG_STYLE_BORDER_WIDTH, 2.0f);
            const alg_color border = indicator_color(self, ALG_STYLE_BORDER_COLOR, state, s->checked,
                                                     kCheckBorderOff, kCheckBorderOn);
            const alg_color fill = indicator_color(self, ALG_STYLE_BACKGROUND, state, s->checked,
                                                   {}, kCheckBgOn);
            const alg_color dot = alg_widget_style_color(self, ALGUI_STYLE_CHECK_COLOR, kCheckTick,
                                                         slot);
            const float radius = side * 0.5f;
            if (s->checked) {
                if (fill.a > 0) alg_canvas_fill_round_rect(canvas, &box, radius, fill);
                const float inner = side * 0.44f;
                alg_rect core{box.x + (side - inner) * 0.5f, box.y + (side - inner) * 0.5f, inner,
                              inner};
                if (dot.a > 0) alg_canvas_fill_round_rect(canvas, &core, inner * 0.5f, dot);
            } else {
                if (fill.a > 0) alg_canvas_fill_round_rect(canvas, &box, radius, fill);
                if (border.a > 0 && bw > 0.0f) alg_canvas_stroke_round_rect(canvas, &box, radius, border, bw);
            }

            const char* text = alg_widget_get_text(self);
            if (text != nullptr && text[0] != '\0') {
                const alg_color fg = alg_widget_style_color(
                    self, ALG_STYLE_TEXT_COLOR,
                    slot == ALG_STATE_DISABLED ? kRadioTextDim : alg_color{232, 236, 244, 255},
                    slot);
                const float gap = 8.0f;
                alg_rect text_rect = body;
                if (on_right) {
                    text_rect.x = body.x + pad;
                    text_rect.w = box.x - gap - text_rect.x;
                } else {
                    text_rect.x = box.x + side + gap;
                    text_rect.w = body.x + body.w - pad - text_rect.x;
                }
                if (text_rect.w > 0.0f) {
                    alg_canvas_draw_text(canvas, self, text, &text_rect, fg, ALG_ALIGN_LEFT,
                                         ALG_VALIGN_MIDDLE);
                }
            }
            // 焦点环：与滑块/选项卡同一处写法、同一个颜色（键盘用户要看得见焦点在哪）
            if (style_on(self, ALGUI_STYLE_FOCUS_RING, true) &&
                alg_widget_get_state(self) == ALG_STATE_FOCUSED) {
                alg_rect ring = box;
                ring.x -= 3.0f;
                ring.y -= 3.0f;
                ring.w += 6.0f;
                ring.h += 6.0f;
                alg_canvas_stroke_round_rect(canvas, &ring, ring.w * 0.5f,
                                             alg_color{96, 150, 220, 200}, 2.0f);
            }
            return 1;
        }

        case ALG_WE_ACTIVATE:
            // 鼠标和键盘激活共用选中逻辑。
            if (!s->checked) {
                radio_apply(self, *s, 1, /*fire=*/true);
                alg_widget_set_focus(self);      // 焦点随选中项移动。
            }
            return 1;

        case ALG_WE_KEY_DOWN: {
            // 方向键同时移动焦点和选中项。
            int32_t dir = 0;
            if (info->key == ALG_KEY_RIGHT || info->key == ALG_KEY_DOWN) dir = 1;
            else if (info->key == ALG_KEY_LEFT || info->key == ALG_KEY_UP) dir = -1;
            if (dir == 0) return 0;
            alg_widget next = radio_step(self, *s, dir);
            if (next == 0) return 1;               // 仅有一个选项时保持当前选择。
            radio_apply(next, *radio_state_of(next), 1, /*fire=*/true);
            alg_widget_set_focus(next);
            return 1;
        }

        default:
            return 0;
    }
}

} // namespace

// 单选钮
int32_t ALG_CALL algui_radio_checked(alg_widget widget) {
    const auto* s = static_cast<const RadioState*>(state_of(widget, kRadioMagic));
    return s != nullptr ? s->checked : 0;
}

void ALG_CALL algui_radio_set_checked(alg_widget widget, int32_t checked) {
    auto* s = static_cast<RadioState*>(state_of(widget, kRadioMagic));
    if (s == nullptr) return;
    // 程序化设置不发回调（与"用户点了"分开，和选项卡/分段控件同一套约定）；
    // checked = 0 只取消自己（组里可能一个都不选），要"选中"才清同组其它。
    radio_apply(widget, *s, checked, /*fire=*/false);
}

void ALG_CALL algui_radio_set_group(alg_widget widget, int32_t group) {
    auto* s = static_cast<RadioState*>(state_of(widget, kRadioMagic));
    if (s == nullptr) return;
    // 只改"谁跟谁互斥"，不追溯：已经在组里选中的那颗不会因为改组号而被清掉
    // （改组号时把两颗都选着是调用方的责任；真要强一致就用 set_checked 重新点一遍）
    s->group = group;
}

int32_t ALG_CALL algui_radio_group(alg_widget widget) {
    const auto* s = static_cast<const RadioState*>(state_of(widget, kRadioMagic));
    return s != nullptr ? s->group : 0;
}

void ALG_CALL algui_radio_on_change(alg_widget widget, algui_radio_change_fn fn, void* user) {
    auto* s = static_cast<RadioState*>(state_of(widget, kRadioMagic));
    if (s == nullptr) return;
    s->on_change = fn;
    s->change_user = user;
}

int32_t algui_radio_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_RADIO;
    cls.user_data_size = static_cast<uint32_t>(sizeof(RadioState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE | ALG_WCF_PRESS_PREVIEW;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &radio_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

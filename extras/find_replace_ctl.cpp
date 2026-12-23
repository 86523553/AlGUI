#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/abi_size.h"
#include "shared/surface_color.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

namespace {

constexpr uint32_t kFrMagic = 0x4652444Cu; // 'FRDL'
constexpr alg_color kFaceColor{236, 233, 216, 255};
constexpr float kDlgFontSize = 12.0f;

constexpr int32_t kFindDefW = 432;
constexpr int32_t kFindDefH = 148;
constexpr int32_t kReplaceDefW = 432;
constexpr int32_t kReplaceDefH = 190;

// 运行时更新的状态位。
constexpr uint32_t kDynamicMask = ALG_FR_DOWN | ALG_FR_WHOLEWORD | ALG_FR_MATCHCASE |
                                  ALG_FR_FINDNEXT | ALG_FR_REPLACE | ALG_FR_REPLACEALL;

std::atomic<int32_t> g_fr_radio_group{71000};

struct FindReplaceState {
    uint32_t magic;
    alg_find_replace_desc desc;
    algui_find_replace_fn on_action;
    void* user;

    alg_widget lbl_find;
    alg_widget edit_find;
    alg_widget lbl_replace;
    alg_widget edit_replace;
    alg_widget chk_whole;
    alg_widget chk_case;
    alg_widget grp_dir;
    alg_widget rad_up;
    alg_widget rad_down;
    alg_widget btn_find_next;
    alg_widget btn_replace;
    alg_widget btn_replace_all;
    alg_widget btn_cancel;
    alg_widget btn_help;

    int32_t radio_group;
    int32_t suppress;
    int32_t terminated;
    int32_t mutated_close;
    float   laid_x, laid_y, laid_w, laid_h;

    int32_t   themed;
    alg_color th_bg;
    alg_color th_text;
    alg_color th_border;
    alg_color th_accent;
    alg_color th_surface;
    alg_color th_btn_bg;
};

FindReplaceState* fr_of(alg_widget w) {
    if (w == 0) return 0;
    auto* s = static_cast<FindReplaceState*>(alg_widget_user_data(w));
    return (s != nullptr && s->magic == kFrMagic) ? s : nullptr;
}

void fr_copy(char* dst, size_t cap, const char* src) {
    if (dst == nullptr || cap == 0) return;
    if (src == nullptr) { dst[0] = '\0'; return; }
    const size_t n = std::strlen(src);
    const size_t take = n < (cap - 1) ? n : (cap - 1);
    if (take > 0) std::memcpy(dst, src, take);
    dst[take] = '\0';
}

bool fr_color_eq(alg_color a, alg_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

alg_color fr_mix(alg_color a, alg_color b, float t) {
    const float k = std::clamp(t, 0.0f, 1.0f);
    auto ch = [k](uint8_t x, uint8_t y) {
        return static_cast<uint8_t>(static_cast<float>(x) +
                                    (static_cast<float>(y) - static_cast<float>(x)) * k + 0.5f);
    };
    return {ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), ch(a.a, b.a)};
}

bool fr_is_enabled(alg_widget w) {
    return w != 0 && alg_widget_get_state(w) != ALG_STATE_DISABLED;
}

// 同步操作按钮的可用状态。
void fr_sync_action_enable(FindReplaceState& s) {
    const char* txt = s.edit_find != 0 ? alg_widget_get_text(s.edit_find) : "";
    const int32_t has_text = (txt != nullptr && txt[0] != '\0') ? 1 : 0;
    if (s.btn_find_next != 0) alg_widget_set_enabled(s.btn_find_next, has_text);
    if (s.desc.mode == ALGUI_FR_MODE_REPLACE) {
        if (s.btn_replace != 0) alg_widget_set_enabled(s.btn_replace, has_text);
        if (s.btn_replace_all != 0) alg_widget_set_enabled(s.btn_replace_all, has_text);
    }
}

void fr_update_state(FindReplaceState& s, uint32_t action_flag, alg_find_replace_desc* out) {
    alg_find_replace_desc st = s.desc;
    st.struct_size = sizeof(alg_find_replace_desc);
    st.flags &= ~(kDynamicMask | ALG_FR_DIALOGTERM);

    if (s.chk_whole != 0 && algui_check_box_is_checked(s.chk_whole) != 0) {
        st.flags |= ALG_FR_WHOLEWORD;
    }
    if (s.chk_case != 0 && algui_check_box_is_checked(s.chk_case) != 0) {
        st.flags |= ALG_FR_MATCHCASE;
    }
    if (st.mode == ALGUI_FR_MODE_FIND) {
        // 未选择向上查找时向下搜索。
        const bool up_checked = (s.rad_up != 0 && algui_radio_checked(s.rad_up) != 0);
        if (!up_checked) st.flags |= ALG_FR_DOWN;
    } else {
        // 替换模式固定向下搜索。
        st.flags |= ALG_FR_DOWN;
    }
    st.flags |= action_flag;

    fr_copy(st.find_utf8, sizeof(st.find_utf8),
            s.edit_find != 0 ? alg_widget_get_text(s.edit_find) : "");
    if (st.mode == ALGUI_FR_MODE_REPLACE && s.edit_replace != 0) {
        fr_copy(st.replace_utf8, sizeof(st.replace_utf8), alg_widget_get_text(s.edit_replace));
    }

    s.desc = st;
    if (out != nullptr) *out = st;
}

void fr_emit_action(alg_widget self, FindReplaceState& s, uint32_t action_flag) {
    if (s.terminated != 0) return;
    alg_find_replace_desc st{};
    fr_update_state(s, action_flag, &st);
    int32_t ret = 0;
    if (s.on_action != nullptr) {
        ret = s.on_action(self, &st, s.user);
    }
    // 查找 / 替换 / 全部替换回调返回 0（未找到匹配项）且查找内容非空时，轻抖查找框给出反馈
    if ((action_flag == ALG_FR_FINDNEXT || action_flag == ALG_FR_REPLACE ||
         action_flag == ALG_FR_REPLACEALL) &&
        ret == 0 && st.find_utf8[0] != '\0' && s.edit_find != 0 && s.on_action != nullptr) {
        algui_edit_box_shake(s.edit_find);
    }
    // 替换成功后将“取消”改为“关闭”。
    if ((action_flag == ALG_FR_REPLACE || action_flag == ALG_FR_REPLACEALL) && ret != 0 &&
        s.mutated_close == 0) {
        s.mutated_close = 1;
        if (s.btn_cancel != 0) alg_widget_set_text(s.btn_cancel, "关闭");
    }
}

void fr_terminate(alg_widget self, FindReplaceState& s) {
    if (s.terminated != 0) return;
    s.terminated = 1;
    alg_find_replace_desc st{};
    fr_update_state(s, ALG_FR_DIALOGTERM, &st);
    if (s.on_action != nullptr) {
        (void)s.on_action(self, &st, s.user);
    }
    // 若由顶层弹层托管，关闭该弹层。
    alg_widget parent = alg_widget_parent(self);
    if (parent != 0 && algui_popup_top() == parent) {
        algui_popup_close(parent);
    }
}

void fr_layout(alg_widget self, FindReplaceState& s) {
    const alg_rect b = alg_widget_get_bounds(self);
    s.laid_x = b.x; s.laid_y = b.y; s.laid_w = b.w; s.laid_h = b.h;
    if (b.w <= 1.0f || b.h <= 1.0f) return;

    const float pad = 12.0f;
    const float gap = 8.0f;
    const float btn_w = 96.0f;
    const float btn_h = 26.0f;
    const float lbl_w = 66.0f;
    const float edit_h = 24.0f;
    const float btn_x = b.x + std::max(pad + lbl_w + 80.0f, b.w - pad - btn_w);
    const float edit_x = b.x + pad + lbl_w + 4.0f;
    const float edit_w = std::max(64.0f, btn_x - gap - edit_x);

    auto place = [](alg_widget w, float x, float y, float ww, float hh) {
        if (w == 0) return;
        const alg_rect r{std::floor(x), std::floor(y), std::max(0.0f, std::floor(ww)),
                         std::max(0.0f, std::floor(hh))};
        alg_widget_set_bounds(w, &r);
    };

    const float row1_y = b.y + pad;
    place(s.lbl_find, b.x + pad, row1_y, lbl_w, edit_h);
    place(s.edit_find, edit_x, row1_y, edit_w, edit_h);

    float opt_y = row1_y + edit_h + 14.0f;
    if (s.desc.mode == ALGUI_FR_MODE_REPLACE) {
        const float row2_y = row1_y + edit_h + 8.0f;
        place(s.lbl_replace, b.x + pad, row2_y, lbl_w, edit_h);
        place(s.edit_replace, edit_x, row2_y, edit_w, edit_h);
        opt_y = row2_y + edit_h + 14.0f;
    }

    // 左侧复选框（全字匹配 / 区分大小写）
    const float chk_w = 136.0f;
    const float chk_h = 22.0f;
    place(s.chk_whole, b.x + pad, opt_y, chk_w, chk_h);
    place(s.chk_case, b.x + pad, opt_y + chk_h + 6.0f, chk_w, chk_h);

    // 方向分组框（仅查找模式）
    if (s.desc.mode == ALGUI_FR_MODE_FIND) {
        const float gx = b.x + pad + chk_w + 8.0f;
        const float gw = std::max(106.0f, btn_x - gap - gx);
        const float gh = 54.0f;
        place(s.grp_dir, gx, opt_y - 4.0f, gw, gh);
        const float half = std::max(44.0f, (gw - 18.0f) * 0.5f);
        place(s.rad_up, gx + 10.0f, opt_y + 18.0f, half, 22.0f);
        place(s.rad_down, gx + 10.0f + half + 4.0f, opt_y + 18.0f, half, 22.0f);
    }

    // 右侧动作按钮列
    float by = row1_y;
    const float bstep = btn_h + 7.0f;
    place(s.btn_find_next, btn_x, by, btn_w, btn_h);
    by += bstep;
    if (s.desc.mode == ALGUI_FR_MODE_REPLACE) {
        place(s.btn_replace, btn_x, by, btn_w, btn_h);
        by += bstep;
        place(s.btn_replace_all, btn_x, by, btn_w, btn_h);
        by += bstep;
    }
    place(s.btn_cancel, btn_x, by, btn_w, btn_h);
    by += bstep;
    if ((s.desc.flags & ALG_FR_SHOWHELP) != 0) {
        place(s.btn_help, btn_x, by, btn_w, btn_h);
    }
}

void fr_sync_theme(alg_widget self, FindReplaceState& s) {
    const alg_color none{0, 0, 0, 0};
    const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kFaceColor, ALG_STYLE_ANY_STATE);
    const alg_color raw_text = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR, none, ALG_STYLE_ANY_STATE);
    const alg_color raw_border = alg_widget_style_color(self, ALG_STYLE_BORDER_COLOR, none, ALG_STYLE_ANY_STATE);
    const alg_color raw_accent = alg_widget_style_color(self, ALGUI_STYLE_FR_ACCENT, none, ALG_STYLE_ANY_STATE);
    const alg_color raw_surface = alg_widget_style_color(self, ALGUI_STYLE_FR_SURFACE, none, ALG_STYLE_ANY_STATE);
    const alg_color raw_btn = alg_widget_style_color(self, ALGUI_STYLE_FR_BUTTON_BG, none, ALG_STYLE_ANY_STATE);

    const bool custom = !fr_color_eq(bg, kFaceColor) || raw_text.a != 0 || raw_border.a != 0 ||
                        raw_accent.a != 0 || raw_surface.a != 0 || raw_btn.a != 0;
    if (!custom && !s.themed) return;
    if (s.themed && fr_color_eq(bg, s.th_bg) && fr_color_eq(raw_text, s.th_text) &&
        fr_color_eq(raw_border, s.th_border) && fr_color_eq(raw_accent, s.th_accent) &&
        fr_color_eq(raw_surface, s.th_surface) && fr_color_eq(raw_btn, s.th_btn_bg)) {
        return;
    }
    s.themed = 1;
    s.th_bg = bg; s.th_text = raw_text; s.th_border = raw_border;
    s.th_accent = raw_accent; s.th_surface = raw_surface; s.th_btn_bg = raw_btn;

    const bool dark = algui::extras::is_dark_surface(bg);
    const alg_color text = raw_text.a ? raw_text
        : (dark ? alg_color{234, 236, 248, 255} : alg_color{30, 32, 46, 255});
    const alg_color muted = fr_mix(text, bg, 0.42f);
    const alg_color border = raw_border.a ? raw_border
        : (dark ? alg_color{66, 68, 86, 255} : alg_color{200, 204, 218, 255});
    const alg_color accent = raw_accent.a ? raw_accent : alg_color{113, 96, 232, 255};
    const alg_color surface = raw_surface.a ? raw_surface
        : (dark ? alg_color{32, 32, 42, 255} : alg_color{255, 255, 255, 255});
    const alg_color btn_bg = raw_btn.a ? raw_btn
        : (dark ? alg_color{44, 44, 56, 255} : alg_color{236, 238, 246, 255});
    const alg_color btn_hover = dark ? fr_mix(btn_bg, {255, 255, 255, 255}, 0.10f)
                                     : fr_mix(btn_bg, {0, 0, 0, 255}, 0.06f);
    const alg_color btn_press = dark ? fr_mix(btn_bg, {0, 0, 0, 255}, 0.14f)
                                     : fr_mix(btn_bg, {0, 0, 0, 255}, 0.12f);
    const alg_color hover_row = dark ? alg_color{50, 50, 66, 255} : alg_color{236, 238, 248, 255};

    for (alg_widget lb : {s.lbl_find, s.lbl_replace}) {
        if (lb != 0) alg_widget_set_style_color_all(lb, ALG_STYLE_TEXT_COLOR, text);
    }
    for (alg_widget ed : {s.edit_find, s.edit_replace}) {
        if (ed == 0) continue;
        alg_widget_set_style_number(ed, ALG_STYLE_BORDER_RADIUS, ed == s.edit_find ? 6.0f : 4.0f,
                                    ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(ed, ALG_STYLE_BORDER_WIDTH, 1.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color_all(ed, ALG_STYLE_BACKGROUND, surface);
        alg_widget_set_style_color_all(ed, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_color(ed, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_FOCUSED);
        alg_widget_set_style_color_all(ed, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_style_color_all(ed, ALGUI_STYLE_PLACEHOLDER_COLOR, muted);
        alg_widget_set_style_color_all(ed, ALGUI_STYLE_CARET_COLOR, text);
        alg_widget_set_style_color_all(ed, ALGUI_STYLE_SELECTION_COLOR, fr_mix(surface, accent, 0.35f));
    }
    if (s.edit_find != 0) {
        alg_widget_set_style_number(s.edit_find, ALGUI_STYLE_SEARCH_MODE, 1.0f, ALG_STYLE_ANY_STATE);
    }
    if (s.grp_dir != 0) {
        alg_widget_set_style_color_all(s.grp_dir, ALG_STYLE_BACKGROUND, bg);
        alg_widget_set_style_color_all(s.grp_dir, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_style_color_all(s.grp_dir, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_number(s.grp_dir, ALG_STYLE_BORDER_RADIUS, 5.0f, ALG_STYLE_ANY_STATE);
    }
    for (alg_widget ck : {s.chk_whole, s.chk_case}) {
        if (ck == 0) continue;
        alg_widget_set_style_color_all(ck, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_style_color(ck, ALG_STYLE_TEXT_COLOR, muted, ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(ck, ALG_STYLE_BACKGROUND, surface);
        alg_widget_set_style_color(ck, ALG_STYLE_BACKGROUND, hover_row, ALG_STATE_HOVER);
        alg_widget_set_style_color(ck, ALG_STYLE_BACKGROUND, accent, ALG_STATE_CHECKED);
        alg_widget_set_style_color_all(ck, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_color(ck, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_HOVER);
        alg_widget_set_style_color(ck, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_FOCUSED);
        alg_widget_set_style_color(ck, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_PRESSED);
        alg_widget_set_style_color(ck, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_CHECKED);
        alg_widget_set_style_color_all(ck, ALGUI_STYLE_CHECK_COLOR, {255, 255, 255, 255});
    }
    for (alg_widget rd : {s.rad_up, s.rad_down}) {
        if (rd == 0) continue;
        alg_widget_set_style_color_all(rd, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_style_color(rd, ALG_STYLE_TEXT_COLOR, muted, ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(rd, ALG_STYLE_BACKGROUND, surface);
        alg_widget_set_style_color(rd, ALG_STYLE_BACKGROUND, accent, ALG_STATE_CHECKED);
        alg_widget_set_style_color_all(rd, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_color(rd, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_HOVER);
        alg_widget_set_style_color(rd, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_FOCUSED);
        alg_widget_set_style_color(rd, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_PRESSED);
        alg_widget_set_style_color(rd, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_CHECKED);
        alg_widget_set_style_color_all(rd, ALGUI_STYLE_CHECK_COLOR, {255, 255, 255, 255});
    }

    auto dress_btn = [&](alg_widget b, alg_color n, alg_color h, alg_color p, alg_color bdr, alg_color fg) {
        if (b == 0) return;
        alg_widget_set_style_number(b, ALG_STYLE_BORDER_RADIUS, 5.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(b, ALG_STYLE_BORDER_WIDTH, 1.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color_all(b, ALG_STYLE_BACKGROUND, n);
        alg_widget_set_style_color(b, ALG_STYLE_BACKGROUND, h, ALG_STATE_HOVER);
        alg_widget_set_style_color(b, ALG_STYLE_BACKGROUND, p, ALG_STATE_PRESSED);
        alg_widget_set_style_color(b, ALG_STYLE_BACKGROUND, fr_mix(bg, btn_bg, 0.45f), ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(b, ALG_STYLE_BORDER_COLOR, bdr);
        alg_widget_set_style_color(b, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_FOCUSED);
        alg_widget_set_style_color(b, ALG_STYLE_BORDER_COLOR, border, ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(b, ALG_STYLE_TEXT_COLOR, fg);
        alg_widget_set_style_color(b, ALG_STYLE_TEXT_COLOR, muted, ALG_STATE_DISABLED);
    };
    const alg_color acc_hover = fr_mix(accent, {255, 255, 255, 255}, 0.12f);
    const alg_color acc_press = fr_mix(accent, {0, 0, 0, 255}, 0.14f);
    dress_btn(s.btn_find_next, accent, acc_hover, acc_press, accent, {255, 255, 255, 255});
    dress_btn(s.btn_replace, btn_bg, btn_hover, btn_press, border, text);
    dress_btn(s.btn_replace_all, btn_bg, btn_hover, btn_press, border, text);
    dress_btn(s.btn_cancel, btn_bg, btn_hover, btn_press, border, text);
    dress_btn(s.btn_help, btn_bg, btn_hover, btn_press, border, text);
}

void ALG_CALL fr_on_find_change(alg_widget, void* user) {
    auto self = alg_widget_from_user(user);
    FindReplaceState* s = fr_of(self);
    if (s == nullptr || s->suppress != 0) return;
    fr_sync_action_enable(*s);
}

void ALG_CALL fr_on_find_next(alg_widget, void* user) {
    auto self = alg_widget_from_user(user);
    FindReplaceState* s = fr_of(self);
    if (s == nullptr || !fr_is_enabled(s->btn_find_next)) return;
    fr_emit_action(self, *s, ALG_FR_FINDNEXT);
}

void ALG_CALL fr_on_replace(alg_widget, void* user) {
    auto self = alg_widget_from_user(user);
    FindReplaceState* s = fr_of(self);
    if (s == nullptr || !fr_is_enabled(s->btn_replace)) return;
    fr_emit_action(self, *s, ALG_FR_REPLACE);
}

void ALG_CALL fr_on_replace_all(alg_widget, void* user) {
    auto self = alg_widget_from_user(user);
    FindReplaceState* s = fr_of(self);
    if (s == nullptr || !fr_is_enabled(s->btn_replace_all)) return;
    fr_emit_action(self, *s, ALG_FR_REPLACEALL);
}

void ALG_CALL fr_on_cancel(alg_widget, void* user) {
    auto self = alg_widget_from_user(user);
    FindReplaceState* s = fr_of(self);
    if (s == nullptr) return;
    fr_terminate(self, *s);
}

void ALG_CALL fr_on_help(alg_widget, void* user) {
    auto self = alg_widget_from_user(user);
    FindReplaceState* s = fr_of(self);
    if (s == nullptr) return;
    fr_emit_action(self, *s, ALG_FR_SHOWHELP);
}

int32_t ALG_CALL fr_on_edit_key(alg_widget, int32_t key, int32_t, int32_t, int32_t, void* user) {
    auto self = alg_widget_from_user(user);
    FindReplaceState* s = fr_of(self);
    if (s == nullptr) return 0;
    if (key == ALG_KEY_ENTER) {
        if (fr_is_enabled(s->btn_find_next)) {
            fr_emit_action(self, *s, ALG_FR_FINDNEXT);
        }
        return 1;
    }
    if (key == ALG_KEY_ESCAPE) {
        fr_terminate(self, *s);
        return 1;
    }
    return 0;
}

void fr_build_children(alg_widget self, FindReplaceState& s) {
    const alg_rect zr{0.0f, 0.0f, 10.0f, 10.0f};
    auto set_font = [](alg_widget w) {
        if (w != 0) alg_widget_set_font_size(w, kDlgFontSize);
    };
    alg_widget_set_style_color(self, ALG_STYLE_BACKGROUND, kFaceColor, ALG_STYLE_ANY_STATE);

    s.lbl_find = alg_label_create(self, &zr, "查找内容:");
    set_font(s.lbl_find);
    s.edit_find = alg_widget_create_ex(self, ALGUI_CLASS_EDIT_BOX, &zr);
    set_font(s.edit_find);
    alg_widget_set_style_number(s.edit_find, ALG_STYLE_PADDING_X, 6.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(s.edit_find, ALG_STYLE_BORDER_WIDTH, 1.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(s.edit_find, ALG_STYLE_BORDER_RADIUS, 3.0f, ALG_STYLE_ANY_STATE);
    algui_edit_box_on_change(s.edit_find, &fr_on_find_change, alg_widget_to_user(self));
    alg_widget_on_key(s.edit_find, &fr_on_edit_key, alg_widget_to_user(self));

    if (s.desc.mode == ALGUI_FR_MODE_REPLACE) {
        s.lbl_replace = alg_label_create(self, &zr, "替换为:");
        set_font(s.lbl_replace);
        s.edit_replace = alg_widget_create_ex(self, ALGUI_CLASS_EDIT_BOX, &zr);
        set_font(s.edit_replace);
        alg_widget_set_style_number(s.edit_replace, ALG_STYLE_PADDING_X, 6.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(s.edit_replace, ALG_STYLE_BORDER_WIDTH, 1.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(s.edit_replace, ALG_STYLE_BORDER_RADIUS, 3.0f, ALG_STYLE_ANY_STATE);
        alg_widget_on_key(s.edit_replace, &fr_on_edit_key, alg_widget_to_user(self));
    }

    // 方向分组框先于单选按钮建立，保证画在单选按钮底层
    if (s.desc.mode == ALGUI_FR_MODE_FIND) {
        s.grp_dir = alg_widget_create_ex(self, ALGUI_CLASS_GROUP_BOX, &zr);
        alg_widget_set_text(s.grp_dir, "方向");
        set_font(s.grp_dir);
        s.radio_group = g_fr_radio_group.fetch_add(1);
        s.rad_up = alg_widget_create_ex(self, ALGUI_CLASS_RADIO, &zr);
        alg_widget_set_text(s.rad_up, "向上");
        set_font(s.rad_up);
        algui_radio_set_group(s.rad_up, s.radio_group);
        s.rad_down = alg_widget_create_ex(self, ALGUI_CLASS_RADIO, &zr);
        alg_widget_set_text(s.rad_down, "向下");
        set_font(s.rad_down);
        algui_radio_set_group(s.rad_down, s.radio_group);
    }

    s.chk_whole = alg_widget_create_ex(self, ALGUI_CLASS_CHECK_BOX, &zr);
    alg_widget_set_text(s.chk_whole, "全字匹配");
    set_font(s.chk_whole);

    s.chk_case = alg_widget_create_ex(self, ALGUI_CLASS_CHECK_BOX, &zr);
    alg_widget_set_text(s.chk_case, "区分大小写");
    set_font(s.chk_case);

    auto make_btn = [&](const char* label, alg_click_fn fn) {
        alg_widget b = alg_button_create(self, &zr, label);
        set_font(b);
        alg_widget_on_click(b, fn, alg_widget_to_user(self));
        return b;
    };
    s.btn_find_next = make_btn("查找下一个", &fr_on_find_next);
    if (s.desc.mode == ALGUI_FR_MODE_REPLACE) {
        s.btn_replace = make_btn("替换", &fr_on_replace);
        s.btn_replace_all = make_btn("全部替换", &fr_on_replace_all);
    }
    s.btn_cancel = make_btn("取消", &fr_on_cancel);
    s.btn_help = make_btn("帮助", &fr_on_help);

    // 应用初始选项和按钮文字。
    const uint32_t fl = s.desc.flags;
    if ((fl & ALG_FR_SHOWHELP) == 0 && s.btn_help != 0) {
        alg_widget_set_visible(s.btn_help, 0);
        alg_widget_set_enabled(s.btn_help, 0);
    }
    algui_check_box_set_checked(s.chk_whole, (fl & ALG_FR_WHOLEWORD) != 0 ? 1 : 0);
    if ((fl & ALG_FR_HIDEWHOLEWORD) != 0) {
        alg_widget_set_visible(s.chk_whole, 0);
        alg_widget_set_enabled(s.chk_whole, 0);
    } else if ((fl & ALG_FR_NOWHOLEWORD) != 0) {
        alg_widget_set_enabled(s.chk_whole, 0);
    }

    algui_check_box_set_checked(s.chk_case, (fl & ALG_FR_MATCHCASE) != 0 ? 1 : 0);
    if ((fl & ALG_FR_HIDEMATCHCASE) != 0) {
        alg_widget_set_visible(s.chk_case, 0);
        alg_widget_set_enabled(s.chk_case, 0);
    } else if ((fl & ALG_FR_NOMATCHCASE) != 0) {
        alg_widget_set_enabled(s.chk_case, 0);
    }

    if (s.desc.mode == ALGUI_FR_MODE_FIND) {
        if ((fl & ALG_FR_HIDEUPDOWN) != 0) {
            alg_widget_set_visible(s.grp_dir, 0);
            alg_widget_set_visible(s.rad_up, 0);
            alg_widget_set_visible(s.rad_down, 0);
            alg_widget_set_enabled(s.rad_up, 0);
            alg_widget_set_enabled(s.rad_down, 0);
        } else if ((fl & ALG_FR_NOUPDOWN) != 0) {
            alg_widget_set_enabled(s.rad_up, 0);
            alg_widget_set_enabled(s.rad_down, 0);
        }
        algui_radio_set_checked((fl & ALG_FR_DOWN) != 0 ? s.rad_down : s.rad_up, 1);
    }

    s.suppress = 1;
    alg_widget_set_text(s.edit_find, s.desc.find_utf8);
    if (s.edit_replace != 0) alg_widget_set_text(s.edit_replace, s.desc.replace_utf8);
    s.suppress = 0;
    fr_sync_action_enable(s);
}

int32_t ALG_CALL fr_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                         void* /*user*/) {
    auto* s = static_cast<FindReplaceState*>(alg_widget_user_data(self));
    if (s == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            std::memset(s, 0, sizeof(*s));
            s->magic = kFrMagic;
            s->desc.struct_size = sizeof(alg_find_replace_desc);
            s->desc.mode = ALGUI_FR_MODE_FIND;
            s->desc.flags = ALG_FR_DOWN;
            s->laid_x = s->laid_y = s->laid_w = s->laid_h = -1.0f;
            return 1;
        case ALG_WE_RESIZE:
            if (s->edit_find != 0) fr_layout(self, *s);
            return 1;
        case ALG_WE_KEY_DOWN:
            if (info != nullptr && info->key == ALG_KEY_ESCAPE) {
                fr_terminate(self, *s);
                return 1;
            }
            if (info != nullptr && info->key == ALG_KEY_ENTER &&
                fr_is_enabled(s->btn_find_next)) {
                fr_emit_action(self, *s, ALG_FR_FINDNEXT);
                return 1;
            }
            return 0;
        case ALG_WE_PAINT: {
            if (s->edit_find == 0) {
                // 允许声明式 JSON 直接实例化 algui.find_replace（懒初始化默认查找态）
                fr_build_children(self, *s);
            }
            const alg_rect b = alg_widget_get_bounds(self);
            if (b.x != s->laid_x || b.y != s->laid_y || b.w != s->laid_w || b.h != s->laid_h) {
                fr_layout(self, *s);
            }
            fr_sync_theme(self, *s);
            if (info != nullptr && info->canvas != nullptr) {
                const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kFaceColor,
                                                            ALG_STYLE_ANY_STATE);
                if (bg.a != 0) {
                    if (s->themed) alg_canvas_fill_round_rect(info->canvas, &b, 6.0f, bg);
                    else alg_canvas_fill_rect(info->canvas, &b, bg);
                }
            }
            return 0;
        }
        case ALG_WE_DESTROY:
            s->magic = 0;
            return 0;
        default:
            return 0;
    }
}

// UTF-8 纯文本查找匹配辅助
bool is_ascii_word_byte(unsigned char c) {
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') || c == '_';
}

uint32_t utf8_decode_at(const char* s, size_t len, size_t pos, size_t* next_pos) {
    if (pos >= len) { if (next_pos) *next_pos = len; return 0; }
    const unsigned char b0 = static_cast<unsigned char>(s[pos]);
    if (b0 < 0x80u) { if (next_pos) *next_pos = pos + 1; return b0; }
    if ((b0 & 0xE0u) == 0xC0u && pos + 1 < len) {
        if (next_pos) *next_pos = pos + 2;
        return ((b0 & 0x1Fu) << 6) | (static_cast<unsigned char>(s[pos + 1]) & 0x3Fu);
    }
    if ((b0 & 0xF0u) == 0xE0u && pos + 2 < len) {
        if (next_pos) *next_pos = pos + 3;
        return ((b0 & 0x0Fu) << 12) |
               ((static_cast<unsigned char>(s[pos + 1]) & 0x3Fu) << 6) |
               (static_cast<unsigned char>(s[pos + 2]) & 0x3Fu);
    }
    if ((b0 & 0xF8u) == 0xF0u && pos + 3 < len) {
        if (next_pos) *next_pos = pos + 4;
        return ((b0 & 0x07u) << 18) |
               ((static_cast<unsigned char>(s[pos + 1]) & 0x3Fu) << 12) |
               ((static_cast<unsigned char>(s[pos + 2]) & 0x3Fu) << 6) |
               (static_cast<unsigned char>(s[pos + 3]) & 0x3Fu);
    }
    if (next_pos) *next_pos = pos + 1;
    return b0;
}

uint32_t utf8_prev_cp(const char* s, size_t pos) {
    if (pos == 0) return 0;
    size_t i = pos - 1;
    while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0u) == 0x80u) --i;
    return utf8_decode_at(s, pos, i, nullptr);
}

bool is_word_cp(uint32_t cp) {
    if (cp < 0x80u) return is_ascii_word_byte(static_cast<unsigned char>(cp));
    // 排除常见中文全角标点与空白
    if (cp >= 0x2000u && cp <= 0x206Fu) return false;
    if (cp >= 0x3000u && cp <= 0x303Fu) return false;
    if ((cp >= 0xFF01u && cp <= 0xFF0Fu) || (cp >= 0xFF1Au && cp <= 0xFF20u) ||
        (cp >= 0xFF3Bu && cp <= 0xFF40u) || (cp >= 0xFF5Bu && cp <= 0xFF65u)) {
        return false;
    }
    return true;
}

unsigned char ascii_lower(unsigned char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<unsigned char>(c - 'A' + 'a') : c;
}

bool match_at(const char* hay, size_t hlen, size_t pos,
              const char* ndl, size_t nlen, bool match_case, bool whole_word) {
    if (pos + nlen > hlen) return false;
    if (match_case) {
        if (std::memcmp(hay + pos, ndl, nlen) != 0) return false;
    } else {
        for (size_t i = 0; i < nlen; ++i) {
            if (ascii_lower(static_cast<unsigned char>(hay[pos + i])) !=
                ascii_lower(static_cast<unsigned char>(ndl[i]))) {
                return false;
            }
        }
    }
    if (whole_word) {
        const uint32_t first_cp = utf8_decode_at(hay, hlen, pos, nullptr);
        const uint32_t last_cp = utf8_prev_cp(hay, pos + nlen);
        if (pos > 0 && is_word_cp(first_cp) && is_word_cp(utf8_prev_cp(hay, pos))) return false;
        if (pos + nlen < hlen && is_word_cp(last_cp) &&
            is_word_cp(utf8_decode_at(hay, hlen, pos + nlen, nullptr))) {
            return false;
        }
    }
    return true;
}

} // namespace

// 公共 C ABI

alg_widget ALG_CALL algui_find_replace_create(alg_widget parent,
                                               const alg_find_replace_desc* initial,
                                               algui_find_replace_fn on_action, void* user) {
    if (!parent || (initial && algui::abi::declared_size(initial) < sizeof(*initial))) return 0;
    const int32_t mode = (initial != nullptr && initial->mode == ALGUI_FR_MODE_REPLACE)
                             ? ALGUI_FR_MODE_REPLACE
                             : ALGUI_FR_MODE_FIND;
    int32_t dw = 0, dh = 0;
    algui_find_replace_measure(mode, &dw, &dh);
    const alg_rect r{0.0f, 0.0f, static_cast<float>(dw), static_cast<float>(dh)};
    alg_widget w = alg_widget_create_ex(parent, ALGUI_CLASS_FIND_REPLACE, &r);
    FindReplaceState* s = fr_of(w);
    if (s == 0) return 0;

    if (initial != nullptr) {
        s->desc = *initial;
        s->desc.find_utf8[sizeof(s->desc.find_utf8) - 1] = '\0';
        s->desc.replace_utf8[sizeof(s->desc.replace_utf8) - 1] = '\0';
        s->desc.mode = mode;
    } else {
        s->desc.mode = ALGUI_FR_MODE_FIND;
        s->desc.flags = ALG_FR_DOWN;
        s->desc.find_utf8[0] = '\0';
        s->desc.replace_utf8[0] = '\0';
    }
    s->desc.struct_size = sizeof(alg_find_replace_desc);
    s->desc.flags &= ~(ALG_FR_FINDNEXT | ALG_FR_REPLACE | ALG_FR_REPLACEALL | ALG_FR_DIALOGTERM);
    s->on_action = on_action;
    s->user = user;

    fr_build_children(w, *s);
    algui_find_replace_resize_to_content(w);
    if (s->edit_find != 0) alg_widget_set_focus(s->edit_find);
    return w;
}

int32_t ALG_CALL algui_find_replace_state(alg_widget dialog,
                                          alg_find_replace_desc* out_state) {
    FindReplaceState* s = fr_of(dialog);
    if (s == nullptr || !algui::abi::output_fits(out_state)) return 0;
    const uint32_t keep = out_state->struct_size;
    fr_update_state(*s, 0u, out_state);
    if (keep != 0) out_state->struct_size = keep;
    return 1;
}

void ALG_CALL algui_find_replace_set_find_text(alg_widget dialog, const char* text_utf8) {
    FindReplaceState* s = fr_of(dialog);
    if (s == 0 || s->edit_find == 0) return;
    s->suppress = 1;
    alg_widget_set_text(s->edit_find, text_utf8 != nullptr ? text_utf8 : "");
    s->suppress = 0;
    fr_copy(s->desc.find_utf8, sizeof(s->desc.find_utf8), text_utf8);
    fr_sync_action_enable(*s);
}

void ALG_CALL algui_find_replace_set_replace_text(alg_widget dialog, const char* text_utf8) {
    FindReplaceState* s = fr_of(dialog);
    if (s == 0 || s->edit_replace == 0) return;
    alg_widget_set_text(s->edit_replace, text_utf8 != nullptr ? text_utf8 : "");
    fr_copy(s->desc.replace_utf8, sizeof(s->desc.replace_utf8), text_utf8);
}

void ALG_CALL algui_find_replace_measure(int32_t mode, int32_t* out_w, int32_t* out_h) {
    const bool repl = (mode == ALGUI_FR_MODE_REPLACE);
    if (out_w != nullptr) *out_w = repl ? kReplaceDefW : kFindDefW;
    if (out_h != nullptr) *out_h = repl ? kReplaceDefH : kFindDefH;
}

int32_t ALG_CALL algui_find_replace_resize_to_content(alg_widget dialog) {
    FindReplaceState* s = fr_of(dialog);
    if (s == nullptr) return 0;
    int32_t w = 0, h = 0;
    algui_find_replace_measure(s->desc.mode, &w, &h);
    float px = 0.0f, py = 0.0f;
    if (alg_widget parent = alg_widget_parent(dialog)) {
        const alg_rect pb = alg_widget_get_bounds(parent);
        px = pb.x;
        py = pb.y;
    }
    const alg_rect want{px, py, static_cast<float>(w), static_cast<float>(h)};
    alg_widget_set_bounds(dialog, &want);
    fr_layout(dialog, *s);
    alg_widget_invalidate(dialog);
    return 1;
}

void ALG_CALL algui_find_replace_close(alg_widget dialog) {
    FindReplaceState* s = fr_of(dialog);
    if (s == nullptr) return;
    fr_terminate(dialog, *s);
}

alg_widget ALG_CALL algui_find_replace_part(alg_widget dialog, int32_t part) {
    FindReplaceState* s = fr_of(dialog);
    if (s == 0) return 0;
    switch (part) {
        case ALGUI_FR_PART_FIND_EDIT:    return s->edit_find;
        case ALGUI_FR_PART_REPLACE_EDIT: return s->edit_replace;
        case ALGUI_FR_PART_WHOLE_WORD:   return s->chk_whole;
        case ALGUI_FR_PART_MATCH_CASE:   return s->chk_case;
        case ALGUI_FR_PART_DIR_UP:       return s->rad_up;
        case ALGUI_FR_PART_DIR_DOWN:     return s->rad_down;
        case ALGUI_FR_PART_FIND_NEXT:    return s->btn_find_next;
        case ALGUI_FR_PART_REPLACE:      return s->btn_replace;
        case ALGUI_FR_PART_REPLACE_ALL:  return s->btn_replace_all;
        case ALGUI_FR_PART_CANCEL:       return s->btn_cancel;
        case ALGUI_FR_PART_HELP:         return s->btn_help;
        default:                         return 0;
    }
}

int32_t ALG_CALL algui_find_text_utf8(const char* haystack_utf8, int32_t start_byte,
                                      const char* needle_utf8, uint32_t flags,
                                      int32_t* out_start_byte, int32_t* out_end_byte) {
    if (haystack_utf8 == nullptr || needle_utf8 == nullptr || needle_utf8[0] == '\0') return 0;
    const size_t hlen = std::strlen(haystack_utf8);
    const size_t nlen = std::strlen(needle_utf8);
    if (nlen == 0 || nlen > hlen) return 0;

    const bool down = (flags & ALG_FR_DOWN) != 0;
    const bool match_case = (flags & ALG_FR_MATCHCASE) != 0;
    const bool whole_word = (flags & ALG_FR_WHOLEWORD) != 0;

    if (down) {
        size_t pos = start_byte < 0 ? 0u : static_cast<size_t>(start_byte);
        if (pos > hlen) return 0;
        while (pos + nlen <= hlen) {
            if (match_at(haystack_utf8, hlen, pos, needle_utf8, nlen, match_case, whole_word)) {
                if (out_start_byte) *out_start_byte = static_cast<int32_t>(pos);
                if (out_end_byte) *out_end_byte = static_cast<int32_t>(pos + nlen);
                return 1;
            }
            size_t next = pos + 1;
            (void)utf8_decode_at(haystack_utf8, hlen, pos, &next);
            pos = next;
        }
        return 0;
    }

    // 向上查找：匹配结束位置 <= start_byte 的最末一个命中
    const size_t limit = start_byte < 0 ? hlen : std::min(hlen, static_cast<size_t>(start_byte));
    if (limit < nlen) return 0;
    size_t best = SIZE_MAX;
    size_t pos = 0;
    while (pos + nlen <= limit) {
        if (match_at(haystack_utf8, hlen, pos, needle_utf8, nlen, match_case, whole_word)) {
            best = pos;
        }
        size_t next = pos + 1;
        (void)utf8_decode_at(haystack_utf8, hlen, pos, &next);
        pos = next;
    }
    if (best == SIZE_MAX) return 0;
    if (out_start_byte) *out_start_byte = static_cast<int32_t>(best);
    if (out_end_byte) *out_end_byte = static_cast<int32_t>(best + nlen);
    return 1;
}

int32_t algui_find_replace_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_FIND_REPLACE;
    cls.user_data_size = static_cast<uint32_t>(sizeof(FindReplaceState));
    cls.flags = ALG_WCF_INTERACTIVE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &fr_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

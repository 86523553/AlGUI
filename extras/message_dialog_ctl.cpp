#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/abi_size.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"
#include "shared/popup_layer.h"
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

namespace {

constexpr uint32_t kMdlgMagic = 0x4D444C47u;   // 'MDLG'
constexpr int32_t  kMdlgButtonCap = 6;         // 常用按钮和自定义按钮合计上限
constexpr int32_t  kMdlgTextCap = 192;
constexpr int32_t  kMdlgInstrCap = 256;
constexpr int32_t  kMdlgContentCap = 1024;
constexpr int32_t  kMdlgFooterCap = 256;
constexpr int32_t  kMdlgVerifCap = 256;
constexpr int32_t  kMdlgExpandedCap = 1024;
constexpr int32_t  kMdlgCtrlCap = 48;

struct MdlgButton {                       // POD
    char    text[128];
    int32_t id;
    int32_t kind;                         // 0 = 常用、1 = 自定义
    int32_t is_default;
    int32_t is_cancel;
    float   x, w;                         // 由 mdlg_layout 填（唯一几何来源）
};

struct MdlgState {                        // POD
    uint32_t magic;
    char     title[kMdlgTextCap];
    char     instruction[kMdlgInstrCap];
    char     content[kMdlgContentCap];
    char     footer[kMdlgFooterCap];
    char     verification[kMdlgVerifCap];
    int32_t  verification_checked;
    int32_t  expando_open;
    float    expando_from, expando_to, expando_h, expando_elapsed;   // 动画四件套（同手风琴）
    char     expanded_text[kMdlgExpandedCap];
    char     expanded_control[kMdlgCtrlCap];
    char     collapsed_control[kMdlgCtrlCap];
    int32_t  common_buttons;
    MdlgButton buttons[kMdlgButtonCap];
    int32_t  button_count;
    int32_t  hover_button;
    int32_t  focus_button;
    int32_t  active_button;
    int32_t  hover_part;                  // 0 无 / 1 勾选项 / 2 展开链接 / 3 单选项
    int32_t  hover_radio;
    int32_t  radio_count, radio_index, radio_default;
    char     radio_texts[6][64];          // 自绘单选项文本
    int32_t  got_result;
    // 几何（mdlg_layout 写，其它地方只读）
    alg_rect title_rect, instruction_rect, content_rect, expando_link_rect, expando_rect;
    alg_rect footer_rect, verification_rect, radio_rect, progress_rect, button_band;
    float    need_w, need_h;              // 内容算出来的"理想尺寸"（resize_to_content 用）
    int32_t  layout_ok;
    alg_widget progress;                 // 进度条孩子（不拥有：生命周期归控件树）
    alg_widget content_link;             // 正文里的超链接孩子（内容含标记时才有）
    algui_message_dialog_fn on_result;
    void*    user;
};

MdlgState* mdlg_of(alg_widget widget) {
    auto* s = static_cast<MdlgState*>(alg_widget_user_data(widget));
    if (s == nullptr || s->magic != kMdlgMagic) return nullptr;
    return s;
}

/// 检查正文是否包含链接。
bool mdlg_content_has_markup(const char* text) {
    return text != nullptr && std::strstr(text, "<a href") != nullptr;
}

/// 按字符簇边界截断后写入定长缓冲区。
void mdlg_copy(const char* src, char* dst, size_t cap) {
    if (dst == nullptr || cap == 0) return;
    const std::string_view sv(src != nullptr ? src : "");
    copy_fit(sv, dst, cap);
}

int32_t mdlg_push_common(MdlgState& s, int32_t flag, const char* text) {
    if ((s.common_buttons & flag) == 0 || s.button_count >= kMdlgButtonCap) return 0;
    MdlgButton& b = s.buttons[s.button_count++];
    mdlg_copy(text, b.text, sizeof(b.text));
    b.id = flag;                       // 位标志同时用作常用按钮的 ID
    b.kind = 0;
    b.is_default = 0;
    b.is_cancel = 0;
    b.x = b.w = 0.0f;
    return 1;
}

/// 造按钮表：常用（固定顺序）+ 自定义（传入顺序）。返回实际个数
void mdlg_build_buttons(MdlgState& s, const alg_message_dialog_desc& d) {
    s.button_count = 0;
    mdlg_push_common(s, ALG_MDLG_BUTTON_OK, "确定");
    mdlg_push_common(s, ALG_MDLG_BUTTON_YES, "是");
    mdlg_push_common(s, ALG_MDLG_BUTTON_NO, "否");
    mdlg_push_common(s, ALG_MDLG_BUTTON_RETRY, "重试");
    mdlg_push_common(s, ALG_MDLG_BUTTON_CANCEL, "取消");
    mdlg_push_common(s, ALG_MDLG_BUTTON_CLOSE, "关闭");
    for (int32_t i = 0; i < d.button_count && s.button_count < kMdlgButtonCap; ++i) {
        MdlgButton& b = s.buttons[s.button_count++];
        mdlg_copy(d.buttons[i].text_utf8, b.text, sizeof(b.text));
        b.id = d.buttons[i].id;
        b.kind = 1;
        b.is_default = 0;
        b.is_cancel = 0;
        b.x = b.w = 0.0f;
    }
    // 缺省/取消：ID 指定优先；没指定缺省就落到"第一个肯定性按钮"（确定→是→重试）
    int32_t fallback = 0;
    for (int32_t i = 0; i < s.button_count; ++i) {
        const int32_t id = s.buttons[i].id;
        if (d.default_button_id != 0 && id == d.default_button_id) fallback = i + 1;
        if (d.cancel_button_id != 0 && id == d.cancel_button_id) s.buttons[i].is_cancel = 1;
    }
    if (fallback > 0) {
        s.buttons[fallback - 1].is_default = 1;
    } else {
        for (int32_t i = 0; i < s.button_count; ++i) {
            const int32_t id = s.buttons[i].id;
            if (id == ALG_MDLG_BUTTON_OK || id == ALG_MDLG_BUTTON_YES ||
                id == ALG_MDLG_BUTTON_RETRY) {
                s.buttons[i].is_default = 1;
                break;
            }
        }
    }
}

/// 量一段文本（无窗口时给 0，不崩）
alg_size mdlg_measure(alg_widget self, const char* text) {
    alg_size sz{0.0f, 0.0f};
    alg_window win = alg_widget_window(self);
    if (win != 0 && text != 0 && text[0] != '\0') {
        sz = alg_window_measure_text(win, self, text, 100000.0f);
    }
    return sz;
}

/// 几何只有这一处：三级文本 / 单选项 / 展开链接与展开区 / 进度条 / 页脚 / 勾选项 /
/// 按钮带与每个按钮的 x,w。绘制、命中、所有 *_rect、验收场锚点全读它。
void mdlg_layout(alg_widget self, MdlgState& s) {
    const alg_rect body = alg_widget_get_bounds(self);
    const float pad_x = style_num(self, ALGUI_STYLE_MDLG_PAD_X, 20.0f);
    const float pad_y = style_num(self, ALGUI_STYLE_MDLG_PAD_Y, 16.0f);
    const float btn_h = style_num(self, ALGUI_STYLE_MDLG_BUTTON_H, 22.0f);
    const float btn_min_w = style_num(self, ALGUI_STYLE_MDLG_BUTTON_MIN_W, 60.0f);
    const float gap_x = style_num(self, ALGUI_STYLE_MDLG_BUTTON_GAP_X, 8.0f);
    const float gap_y = style_num(self, ALGUI_STYLE_MDLG_BUTTON_GAP_Y, 6.0f);
    const float instr_size = style_num(self, ALGUI_STYLE_MDLG_INSTRUCTION_SIZE, 18.0f);

    float y = 0.0f;
    float max_w = 0.0f;
    // ① 标题栏（空 ⇒ 整个不占高）
    if (s.title[0] != '\0') {
        const alg_size sz = mdlg_measure(self, s.title);
        const float h = sz.h > 0.0f ? sz.h : 18.0f;
        s.title_rect = alg_rect{0.0f, 0.0f, body.w, h + gap_y};
        y = s.title_rect.h;
    } else {
        s.title_rect = alg_rect{0.0f, 0.0f, 0.0f, 0.0f};
    }
    y += pad_y;
    // ② 主指令（只有这一块用 instruction-size）
    if (s.instruction[0] != '\0') {
        const alg_size sz = mdlg_measure(self, s.instruction);
        const float h = sz.h > 0.0f ? sz.h : instr_size + 4.0f;
        s.instruction_rect = alg_rect{pad_x, y, body.w - pad_x * 2.0f, h};
        if (sz.w > max_w) max_w = sz.w;
        y += h + gap_y;
    } else {
        s.instruction_rect = alg_rect{pad_x, y, 0.0f, 0.0f};
    }
    // ③ 正文（纯文本自己画；含标记时那里放着 hyperlink 孩子）
    if (s.content[0] != '\0') {
        const alg_size sz = mdlg_measure(self, s.content);
        const float h = sz.h > 0.0f ? sz.h : 18.0f;
        s.content_rect = alg_rect{pad_x, y, body.w - pad_x * 2.0f, h};
        if (sz.w > max_w) max_w = sz.w;
        y += h + gap_y;
    } else {
        s.content_rect = alg_rect{pad_x, y, 0.0f, 0.0f};
    }
    if (s.content_link != 0) {
        // 正文是超链接孩子：它的外框就是正文矩形（排版/命中归它）
        const alg_rect b = alg_widget_get_bounds(self);
        const alg_rect lr{b.x + s.content_rect.x, b.y + s.content_rect.y, s.content_rect.w,
                          s.content_rect.h};
        alg_widget_set_bounds(s.content_link, &lr);
    }
    // 单选项每行显示一个。
    if (s.radio_count > 0) {
        const float row_h = mdlg_measure(self, "国").h > 0.0f ? mdlg_measure(self, "国").h : 18.0f;
        s.radio_rect = alg_rect{pad_x, y, body.w - pad_x * 2.0f, row_h * s.radio_count};
        y += s.radio_rect.h + gap_y;
    } else {
        s.radio_rect = alg_rect{pad_x, y, 0.0f, 0.0f};
    }
    // ⑤ 展开链接（那颗"更多/更少"）
    if (s.expanded_text[0] != '\0') {
        const char* label = s.expando_open != 0 ? s.expanded_control : s.collapsed_control;
        const alg_size sz = mdlg_measure(self, label);
        const float h = sz.h > 0.0f ? sz.h : 18.0f;
        const float w = (sz.w > 0.0f ? sz.w : 60.0f) + 18.0f;   // 给指示器留位置
        s.expando_link_rect = alg_rect{pad_x, y, w, h};
        y += h + gap_y;
    } else {
        s.expando_link_rect = alg_rect{pad_x, y, 0.0f, 0.0f};
    }
    // ⑥ 展开区（高度 = 缓动后的 expando_h；收起 ⇒ 0，不占位、不命中）
    const float shown = s.expando_h;
    s.expando_rect = alg_rect{pad_x, y, body.w - pad_x * 2.0f, shown};
    y += shown + (shown > 0.0f ? gap_y : 0.0f);
    // ⑦ 进度条（有孩子才有）
    if (s.progress != 0) {
        s.progress_rect = alg_rect{pad_x, y, body.w - pad_x * 2.0f, 12.0f};
        const alg_rect b = alg_widget_get_bounds(self);
        const alg_rect pr{b.x + s.progress_rect.x, b.y + s.progress_rect.y, s.progress_rect.w,
                          s.progress_rect.h};
        alg_widget_set_bounds(s.progress, &pr);
        y += 12.0f + gap_y;
    } else {
        s.progress_rect = alg_rect{pad_x, y, 0.0f, 0.0f};
    }
    // ⑧ 按钮带：勾选项在左、按钮右对齐（没有勾选项也整行右对齐，不留空洞）
    y += gap_y;
    s.button_band = alg_rect{0.0f, y, body.w, btn_h + gap_y * 2.0f};
    const float band_cy = s.button_band.y + s.button_band.h * 0.5f;
    float right = body.w - pad_x;
    for (int32_t i = s.button_count - 1; i >= 0; --i) {     // 从右往左排
        MdlgButton& b = s.buttons[i];
        const alg_size sz = mdlg_measure(self, b.text);
        b.w = (sz.w > 0.0f ? sz.w : btn_min_w - 16.0f) + 16.0f;
        if (b.w < btn_min_w) b.w = btn_min_w;
        b.x = right - b.w;
        right -= b.w + gap_x;
    }
    if (s.verification[0] != '\0') {
        const alg_size sz = mdlg_measure(self, s.verification);
        const float h = sz.h > 0.0f ? sz.h : 18.0f;
        s.verification_rect = alg_rect{pad_x, band_cy - h * 0.5f,
                                       (sz.w > 0.0f ? sz.w : 80.0f) + 22.0f, h};
    } else {
        s.verification_rect = alg_rect{0.0f, 0.0f, 0.0f, 0.0f};
    }
    y = s.button_band.y + s.button_band.h;
    // ⑨ 页脚
    if (s.footer[0] != '\0') {
        const alg_size sz = mdlg_measure(self, s.footer);
        const float h = sz.h > 0.0f ? sz.h : 16.0f;
        s.footer_rect = alg_rect{pad_x, y + gap_y, body.w - pad_x * 2.0f, h};
        y = s.footer_rect.y + h;
    } else {
        s.footer_rect = alg_rect{0.0f, 0.0f, 0.0f, 0.0f};
    }
    y += pad_y;
    // 内容算出来的"理想尺寸"（resize_to_content 用；宽度夹在 min/max 之间）
    const float min_w = style_num(self, ALGUI_STYLE_MDLG_MIN_W, 320.0f);
    const float style_max_w = style_num(self, ALGUI_STYLE_MDLG_MAX_W, 560.0f);
    float want_w = max_w + pad_x * 2.0f;                 // max_w = 量出来的最宽一行
    if (style_max_w > 0.0f && want_w > style_max_w) want_w = style_max_w;
    if (want_w < min_w) want_w = min_w;
    s.need_w = want_w;
    s.need_h = y < style_num(self, ALGUI_STYLE_MDLG_MIN_H, 160.0f)
                   ? style_num(self, ALGUI_STYLE_MDLG_MIN_H, 160.0f)
                   : y;
    s.layout_ok = 1;
}

/// 按钮三态底（代码优先级：按下 > 悬停 > 常态；子部件不用状态槽，见文件头）
alg_color mdlg_button_bg(alg_widget self, const MdlgState& s, int32_t index) {
    const alg_color normal = alg_widget_style_color(self, ALGUI_STYLE_MDLG_BUTTON_BG,
                                                    alg_color{0xE7, 0xEC, 0xF4, 255},
                                                    ALG_STYLE_ANY_STATE);
    if (index == s.active_button) {
        return alg_widget_style_color(self, ALGUI_STYLE_MDLG_BUTTON_PRESSED_BG,
                                      alg_color{0xC9, 0xD8, 0xEF, 255}, ALG_STYLE_ANY_STATE);
    }
    if (index == s.hover_button) {
        return alg_widget_style_color(self, ALGUI_STYLE_MDLG_BUTTON_HOVER_BG,
                                      alg_color{0xD8, 0xE3, 0xF5, 255}, ALG_STYLE_ANY_STATE);
    }
    return normal;
}

/// button_id 非零时先通知再关闭，为零时直接关闭。
void mdlg_finish(alg_widget self, MdlgState& s, int32_t button_id) {
    if (button_id != 0 && s.got_result == 0) {
        s.got_result = 1;
        if (s.on_result != nullptr) s.on_result(self, ALG_MDLG_EVENT_BUTTON_CLICKED, button_id,
                                                s.user);
    }
    // 关闭弹层会销毁控件，此后不能访问 s。
    alg_widget top = algui_popup_top();
    alg_widget panel = top;
    if (panel != 0) algui_popup_close(panel);
}

/// 正文里那个超链接孩子的激活回调 → 转成对话框的 HYPERLINK_CLICKED 通知（不关对话框）
void ALG_CALL mdlg_link_activated(alg_widget /*link*/, int32_t index, const char* /*url*/,
                                  void* user) {
    alg_widget dlg = alg_widget_from_user(user);
    MdlgState* s = mdlg_of(dlg);
    if (s != nullptr && s->on_result != nullptr) {
        s->on_result(dlg, ALG_MDLG_EVENT_HYPERLINK_CLICKED, index, s->user);
    }
}

int32_t mdlg_hit_radio(const MdlgState& s, float x, float y) {
    if (s.radio_count <= 0 || s.radio_rect.h <= 0.0f) return -1;
    if (x < s.radio_rect.x || x > s.radio_rect.x + s.radio_rect.w) return -1;
    if (y < s.radio_rect.y || y > s.radio_rect.y + s.radio_rect.h) return -1;
    const float row_h = s.radio_rect.h / static_cast<float>(s.radio_count);
    const int32_t idx = static_cast<int32_t>((y - s.radio_rect.y) / row_h);
    return idx >= 0 && idx < s.radio_count ? idx : -1;
}

int32_t ALG_CALL mdlg_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                           void* /*user*/) {
    auto* s = static_cast<MdlgState*>(alg_widget_user_data(self));
    if (s == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            s->magic = kMdlgMagic;
            s->title[0] = s->instruction[0] = s->content[0] = s->footer[0] = '\0';
            s->verification[0] = s->expanded_text[0] = '\0';
            s->expanded_control[0] = s->collapsed_control[0] = '\0';
            s->verification_checked = 0;
            s->expando_open = 0;
            s->expando_from = s->expando_to = s->expando_h = s->expando_elapsed = 0.0f;
            s->common_buttons = 0;
            s->button_count = 0;
            s->hover_button = s->focus_button = s->active_button = -1;
            s->hover_part = 0;
            s->hover_radio = -1;
            s->radio_count = 0;
            s->radio_index = -1;
            s->radio_default = -1;
            s->got_result = 0;
            s->layout_ok = 0;
            s->need_w = s->need_h = 0.0f;
            s->progress = 0;
            s->content_link = 0;
            s->on_result = nullptr;
            s->user = nullptr;
            s->title_rect = s->instruction_rect = s->content_rect = alg_rect{0, 0, 0, 0};
            s->expando_link_rect = s->expando_rect = s->footer_rect = alg_rect{0, 0, 0, 0};
            s->verification_rect = s->radio_rect = s->progress_rect = alg_rect{0, 0, 0, 0};
            s->button_band = alg_rect{0, 0, 0, 0};
            alg_widget_set_focusable(self, 1);
            return 1;

        case ALG_WE_TICK: {
            const float ms = style_num(self, ALGUI_STYLE_MDLG_ANIMATION_MS, 220.0f);
            if (s->expando_h == s->expando_to) return 0;
            s->expando_elapsed += info->delta;
            const float t = ms > 1.0f ? (s->expando_elapsed / ms) : 1.0f;
            const float eased = alg_easing_eval(ALG_EASE_IN_OUT_CUBIC, t > 1.0f ? 1.0f : t);
            s->expando_h = s->expando_from + (s->expando_to - s->expando_from) * eased;
            if (t >= 1.0f) {
                s->expando_h = s->expando_to;
                s->expando_from = s->expando_to;
            }
            alg_widget_invalidate(self);
            return s->expando_h != s->expando_to ? 1 : 0;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            // 绘制时补请求动画帧，使程序设置的值也能触发动画。
            if (s->expando_h != s->expando_to) alg_widget_request_frame(self, 8.0f);
            mdlg_layout(self, *s);
            const alg_rect body = alg_widget_get_bounds(self);
            // 绘制前将控件局部坐标转换为窗口坐标。
            const float ox = body.x;
            const float oy = body.y;
            const alg_color text_c = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR,
                                                            alg_color{34, 38, 43, 255},
                                                            ALG_STYLE_ANY_STATE);
            // 标题栏
            if (s->title_rect.h > 0.0f) {
                const alg_color tbg = alg_widget_style_color(self, ALGUI_STYLE_MDLG_TITLE_BG,
                                                             alg_color{0, 0, 0, 0},
                                                             ALG_STYLE_ANY_STATE);
                const alg_rect tr{ox, oy + s->title_rect.y, s->title_rect.w, s->title_rect.h};
                if (tbg.a != 0) alg_canvas_fill_rect(canvas, &tr, tbg);
                const alg_rect tt{ox + 20.0f, oy + s->title_rect.y, s->title_rect.w - 40.0f,
                                  s->title_rect.h - 6.0f};
                const alg_color tc = alg_widget_style_color(self, ALGUI_STYLE_MDLG_TITLE_COLOR,
                                                            text_c, ALG_STYLE_ANY_STATE);
                if (s->title[0] != '\0') {
                    alg_canvas_draw_text(canvas, self, s->title, &tt, tc, ALG_ALIGN_LEFT,
                                         ALG_VALIGN_MIDDLE);
                }
            }
            // 主指令（大号）
            if (s->instruction[0] != '\0') {
                const alg_rect r{ox + s->instruction_rect.x, oy + s->instruction_rect.y,
                                 s->instruction_rect.w, s->instruction_rect.h};
                const alg_color ic = alg_widget_style_color(
                    self, ALGUI_STYLE_MDLG_INSTRUCTION_COLOR, text_c, ALG_STYLE_ANY_STATE);
                alg_canvas_draw_text(canvas, self, s->instruction, &r, ic, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_MIDDLE);
            }
            // 正文（纯文本才自己画；含标记时那里是 hyperlink 孩子）
            if (s->content[0] != '\0' && s->content_link == 0) {
                const alg_rect r{ox + s->content_rect.x, oy + s->content_rect.y,
                                 s->content_rect.w, s->content_rect.h};
                alg_canvas_draw_text(canvas, self, s->content, &r, text_c, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_MIDDLE);
            }
            // 单选项（自己画：一个圈 + 选中时的实心点 + 文本）
            for (int32_t i = 0; i < s->radio_count; ++i) {
                const float row_h = s->radio_rect.h / static_cast<float>(s->radio_count);
                const float cy = s->radio_rect.y + row_h * (static_cast<float>(i) + 0.5f);
                const alg_rect ring{ox + s->radio_rect.x, oy + cy - 5.0f, 10.0f, 10.0f};
                alg_canvas_stroke_round_rect(canvas, &ring, 5.0f, text_c, 1.0f);
                if (i == s->radio_index) {
                    const alg_rect dot{ox + s->radio_rect.x + 3.0f, oy + cy - 2.0f, 4.0f, 4.0f};
                    alg_canvas_fill_rect(canvas, &dot, text_c);
                }
                const alg_rect tr{ox + s->radio_rect.x + 16.0f, oy + cy - row_h * 0.5f,
                                  s->radio_rect.w - 16.0f, row_h};
                char label[64];
                std::snprintf(label, sizeof(label), "选项 %d", i + 1);   // 文本由调用方在 desc 里给
                (void)label;
                if (s->radio_texts[i][0] != '\0') {
                    alg_canvas_draw_text(canvas, self, s->radio_texts[i], &tr, text_c,
                                         ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                }
            }
            // 展开链接（"更多 ▾"）
            if (s->expanded_text[0] != '\0') {
                const char* label = s->expando_open != 0 ? s->expanded_control
                                                         : s->collapsed_control;
                const alg_rect r{ox + s->expando_link_rect.x, oy + s->expando_link_rect.y,
                                 s->expando_link_rect.w, s->expando_link_rect.h};
                alg_canvas_draw_text(canvas, self, label, &r, alg_color{0x2E, 0x6E, 0xD0, 255},
                                     ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                // 指示器：三角（内切的多边形，与手风琴同名同义）
                const float cx = ox + s->expando_link_rect.x + s->expando_link_rect.w - 8.0f;
                const float cy = oy + s->expando_link_rect.y + s->expando_link_rect.h * 0.5f;
                alg_point tri[3];
                if (s->expando_open != 0) {          // ▲ 收起
                    tri[0] = alg_point{cx - 4.0f, cy + 3.0f};
                    tri[1] = alg_point{cx + 4.0f, cy + 3.0f};
                    tri[2] = alg_point{cx, cy - 3.0f};
                } else {                             // ▼ 展开
                    tri[0] = alg_point{cx - 4.0f, cy - 3.0f};
                    tri[1] = alg_point{cx + 4.0f, cy - 3.0f};
                    tri[2] = alg_point{cx, cy + 3.0f};
                }
                alg_canvas_fill_polygon(canvas, tri, 3, alg_color{0x2E, 0x6E, 0xD0, 255});
            }
            // 展开区（高度已经缓动过，这里直接用；底色缺省透明）
            if (s->expando_rect.h > 0.5f) {
                const alg_color eb = alg_widget_style_color(self, ALGUI_STYLE_MDLG_EXPANDO_BG,
                                                            alg_color{0, 0, 0, 0},
                                                            ALG_STYLE_ANY_STATE);
                const alg_rect r{ox + s->expando_rect.x, oy + s->expando_rect.y,
                                 s->expando_rect.w, s->expando_rect.h};
                if (eb.a != 0) alg_canvas_fill_rect(canvas, &r, eb);
                const alg_rect tr{ox + s->expando_rect.x + 4.0f, oy + s->expando_rect.y + 4.0f,
                                  s->expando_rect.w - 8.0f, s->expando_rect.h - 8.0f};
                alg_canvas_draw_text(canvas, self, s->expanded_text, &tr, text_c, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_TOP);
            }
            // 勾选项（自己画：方框 + 对勾两条线）
            if (s->verification[0] != '\0') {
                // 边框使用四条像素对齐的矩形，防止描边落在半像素处。
                const float box_x = std::floor(ox + s->verification_rect.x);
                const float box_y = std::floor(oy + s->verification_rect.y +
                                               (s->verification_rect.h - 14.0f) * 0.5f);
                const alg_rect box{box_x, box_y, 14.0f, 14.0f};
                const alg_color bc = alg_widget_style_color(self, ALGUI_STYLE_MDLG_VERIFICATION_BOX,
                                                            alg_color{0x6E, 0x76, 0x85, 255},
                                                            ALG_STYLE_ANY_STATE);
                const alg_rect edge_top{box.x, box.y, box.w, 1.0f};
                const alg_rect edge_bottom{box.x, box.y + box.h - 1.0f, box.w, 1.0f};
                const alg_rect edge_left{box.x, box.y, 1.0f, box.h};
                const alg_rect edge_right{box.x + box.w - 1.0f, box.y, 1.0f, box.h};
                alg_canvas_fill_rect(canvas, &edge_top, bc);
                alg_canvas_fill_rect(canvas, &edge_bottom, bc);
                alg_canvas_fill_rect(canvas, &edge_left, bc);
                alg_canvas_fill_rect(canvas, &edge_right, bc);
                if (s->verification_checked != 0) {
                    const alg_color cc = alg_widget_style_color(
                        self, ALGUI_STYLE_MDLG_VERIFICATION_CHECK_COLOR,
                        alg_color{0x2E, 0x86, 0x60, 255}, ALG_STYLE_ANY_STATE);
                    // 对勾 = 两条线（不用字形，字体差异就不会影响它）
                    const alg_rect l1{box.x + 3.0f, box.y + 7.0f, 4.0f, 1.5f};
                    const alg_rect l2{box.x + 6.0f, box.y + 4.0f, 6.0f, 1.5f};
                    alg_canvas_fill_rect(canvas, &l1, cc);
                    alg_canvas_fill_rect(canvas, &l2, cc);
                }
                const alg_rect tr{ox + s->verification_rect.x + 20.0f,
                                  oy + s->verification_rect.y, s->verification_rect.w - 20.0f,
                                  s->verification_rect.h};
                alg_canvas_draw_text(canvas, self, s->verification, &tr, text_c, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_MIDDLE);
            }
            // 按钮带
            const alg_color btn_text = alg_widget_style_color(self, ALGUI_STYLE_MDLG_BUTTON_COLOR,
                                                              text_c, ALG_STYLE_ANY_STATE);
            for (int32_t i = 0; i < s->button_count; ++i) {
                const MdlgButton& b = s->buttons[i];
                const alg_rect r{ox + b.x, oy + s->button_band.y + 6.0f, b.w,
                                 s->button_band.h - 12.0f};
                alg_canvas_fill_round_rect(canvas, &r, 4.0f, mdlg_button_bg(self, *s, i));
                alg_canvas_draw_text(canvas, self, b.text, &r, btn_text, ALG_ALIGN_CENTER,
                                     ALG_VALIGN_MIDDLE);
                if (i == s->focus_button) {
                    const alg_rect ring{r.x - 1.0f, r.y - 1.0f, r.w + 2.0f, r.h + 2.0f};
                    alg_canvas_stroke_round_rect(canvas, &ring, 5.0f, btn_text, 1.0f);
                }
            }
            // 页脚（上面一条 1px 线；透明 = 不画）
            if (s->footer[0] != '\0') {
                const alg_color lc = alg_widget_style_color(self, ALGUI_STYLE_MDLG_FOOTER_LINE_COLOR,
                                                            alg_color{0, 0, 0, 0},
                                                            ALG_STYLE_ANY_STATE);
                if (lc.a != 0) {
                    const alg_rect ln{ox, oy + s->footer_rect.y - 3.0f, body.w, 1.0f};
                    alg_canvas_fill_rect(canvas, &ln, lc);
                }
                const alg_rect r{ox + s->footer_rect.x, oy + s->footer_rect.y, s->footer_rect.w,
                                 s->footer_rect.h};
                const alg_color fc = alg_widget_style_color(self, ALGUI_STYLE_MDLG_FOOTER_COLOR,
                                                            alg_color{0x6E, 0x76, 0x85, 255},
                                                            ALG_STYLE_ANY_STATE);
                alg_canvas_draw_text(canvas, self, s->footer, &r, fc, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_MIDDLE);
            }
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            const int32_t hit = algui_message_dialog_hit_button(self, info->x, info->y);
            const int32_t radio = mdlg_hit_radio(*s, info->x, info->y);
            const bool on_verif =
                s->verification_rect.w > 0.0f && info->x >= s->verification_rect.x &&
                info->x <= s->verification_rect.x + s->verification_rect.w &&
                info->y >= s->verification_rect.y &&
                info->y <= s->verification_rect.y + s->verification_rect.h;
            const bool on_exp = s->expanded_text[0] != '\0' &&
                                info->x >= s->expando_link_rect.x &&
                                info->x <= s->expando_link_rect.x + s->expando_link_rect.w &&
                                info->y >= s->expando_link_rect.y &&
                                info->y <= s->expando_link_rect.y + s->expando_link_rect.h;
            if (hit != s->hover_button || radio != s->hover_radio || on_verif != (s->hover_part == 1) ||
                on_exp != (s->hover_part == 2)) {
                s->hover_button = hit;
                s->hover_radio = radio;
                s->hover_part = on_verif ? 1 : (on_exp ? 2 : (radio >= 0 ? 3 : 0));
                alg_widget_invalidate(self);
            }
            return (hit >= 0 || radio >= 0 || on_verif || on_exp) ? 1 : 0;
        }

        case ALG_WE_POINTER_LEAVE:
            s->hover_button = -1;
            s->hover_radio = -1;
            s->hover_part = 0;
            alg_widget_invalidate(self);
            return 0;

        case ALG_WE_POINTER_DOWN: {
            s->active_button = algui_message_dialog_hit_button(self, info->x, info->y);
            if (s->active_button >= 0) {
                s->focus_button = s->active_button;
                alg_widget_set_focus(self);
                alg_widget_invalidate(self);
            }
            return s->active_button >= 0 ? 1 : 0;
        }

        case ALG_WE_POINTER_UP: {
            const int32_t hit = algui_message_dialog_hit_button(self, info->x, info->y);
            const int32_t was = s->active_button;
            s->active_button = -1;
            if (hit >= 0 && hit == was) {
                const int32_t id = s->buttons[hit].id;
                mdlg_finish(self, *s, id);
                return 1;
            }
            // 勾选项 / 展开链接 / 单选项：都不关，只发通知
            if (s->verification_rect.w > 0.0f && info->x >= s->verification_rect.x &&
                info->x <= s->verification_rect.x + s->verification_rect.w &&
                info->y >= s->verification_rect.y &&
                info->y <= s->verification_rect.y + s->verification_rect.h) {
                s->verification_checked = s->verification_checked == 0 ? 1 : 0;
                alg_widget_invalidate(self);
                if (s->on_result != nullptr) {
                    s->on_result(self, ALG_MDLG_EVENT_VERIFICATION_CLICKED,
                                 s->verification_checked, s->user);
                }
                return 1;
            }
            if (s->expanded_text[0] != '\0' && info->x >= s->expando_link_rect.x &&
                info->x <= s->expando_link_rect.x + s->expando_link_rect.w &&
                info->y >= s->expando_link_rect.y &&
                info->y <= s->expando_link_rect.y + s->expando_link_rect.h) {
                const int32_t want = s->expando_open == 0 ? 1 : 0;
                algui_message_dialog_set_expando_open(self, want);
                if (s->on_result != nullptr) {
                    s->on_result(self, ALG_MDLG_EVENT_EXPANDO_BUTTON_CLICKED, want, s->user);
                }
                return 1;
            }
            const int32_t radio = mdlg_hit_radio(*s, info->x, info->y);
            if (radio >= 0) {
                s->radio_index = radio;
                alg_widget_invalidate(self);
                if (s->on_result != nullptr) {
                    s->on_result(self, ALG_MDLG_EVENT_NAVIGATED, radio, s->user);
                }
                return 1;
            }
            return 0;
        }

        case ALG_WE_KEY_DOWN: {
            switch (info->key) {
                case ALG_KEY_TAB: {
                    if (s->button_count <= 0) return 0;
                    const int32_t dir = info->shift != 0 ? -1 : 1;
                    const int32_t next = (s->focus_button < 0 ? (dir > 0 ? 0 : s->button_count - 1)
                                                              : s->focus_button + dir);
                    if (next < 0 || next >= s->button_count) return 0;   // 走到两头交出去
                    s->focus_button = next;
                    alg_widget_invalidate(self);
                    return 1;
                }
                case ALG_KEY_LEFT:
                case ALG_KEY_RIGHT: {
                    if (s->button_count <= 0) return 0;
                    const int32_t dir = info->key == ALG_KEY_LEFT ? -1 : 1;
                    int32_t next = (s->focus_button < 0 ? 0 : s->focus_button + dir);
                    if (next < 0) next = s->button_count - 1;
                    if (next >= s->button_count) next = 0;
                    s->focus_button = next;
                    alg_widget_invalidate(self);
                    return 1;
                }
                case ALG_KEY_SPACE:
                case ALG_KEY_ENTER: {
                    if (s->focus_button < 0 || s->focus_button >= s->button_count) {
                        // 回车优先激活默认按钮。
                        if (info->key != ALG_KEY_ENTER) return 0;
                        for (int32_t i = 0; i < s->button_count; ++i) {
                            if (s->buttons[i].is_default != 0) {
                                const int32_t id = s->buttons[i].id;
                                mdlg_finish(self, *s, id);
                                return 1;
                            }
                        }
                        return 0;
                    }
                    const int32_t id = s->buttons[s->focus_button].id;
                    mdlg_finish(self, *s, id);
                    return 1;
                }
                case ALG_KEY_ESCAPE: {
                    // Esc 触发指定的取消按钮。
                    for (int32_t i = 0; i < s->button_count; ++i) {
                        if (s->buttons[i].is_cancel != 0) {
                            const int32_t id = s->buttons[i].id;
                            mdlg_finish(self, *s, id);
                            return 1;
                        }
                    }
                    return 0;
                }
                default:
                    return 0;
            }
        }

        case ALG_WE_CURSOR_QUERY: {
            // 按钮/勾选项/展开链接/单选项上给手型；其余"没意见"（回落类光标 = 箭头）
            if (algui_message_dialog_hit_button(self, info->x, info->y) >= 0) return ALG_CURSOR_HAND;
            if (mdlg_hit_radio(*s, info->x, info->y) >= 0) return ALG_CURSOR_HAND;
            if (s->verification_rect.w > 0.0f && info->x >= s->verification_rect.x &&
                info->x <= s->verification_rect.x + s->verification_rect.w &&
                info->y >= s->verification_rect.y &&
                info->y <= s->verification_rect.y + s->verification_rect.h) {
                return ALG_CURSOR_HAND;
            }
            if (s->expanded_text[0] != '\0' && info->x >= s->expando_link_rect.x &&
                info->x <= s->expando_link_rect.x + s->expando_link_rect.w &&
                info->y >= s->expando_link_rect.y &&
                info->y <= s->expando_link_rect.y + s->expando_link_rect.h) {
                return ALG_CURSOR_HAND;
            }
            return -1;
        }

        case ALG_WE_FOCUS_IN:
        case ALG_WE_FOCUS_OUT:
            alg_widget_invalidate(self);
            return 0;

        default:
            return 0;
    }
}

}  // namespace

} // namespace

// 消息框和任务对话框的公共接口。

alg_widget ALG_CALL algui_message_dialog_create(alg_widget parent,
                                                 const alg_message_dialog_desc* desc) {
    if (!parent || !desc || algui::abi::declared_size(desc) < sizeof(*desc)) return 0;
    if (algui_popup_top() != parent) return 0;
    // ② 一个按钮都没有的"对话框"不是对话框
    if (desc->button_count < 0 || desc->button_count > kMdlgButtonCap) return 0;
    if (desc->common_buttons == 0 && desc->button_count <= 0) return 0;
    // ③ 自定义按钮 ID 必须 > 100 且不重复（常用按钮占 1..32）
    for (int32_t i = 0; i < desc->button_count; ++i) {
        const int32_t id = desc->buttons != nullptr ? desc->buttons[i].id : 0;
        if (id <= 100) return 0;
        for (int32_t j = 0; j < i; ++j) {
            if (desc->buttons[j].id == id) return 0;
        }
    }
    const alg_rect r{0.0f, 0.0f, 100.0f, 100.0f};      // 尺寸随后由 resize_to_content 定
    alg_widget w = alg_widget_create_ex(parent, ALGUI_CLASS_MESSAGE_DIALOG, &r);
    if (w == 0) return 0;
    auto* s = mdlg_of(w);
    if (s == 0) return 0;
    mdlg_copy(desc->title, s->title, sizeof(s->title));
    mdlg_copy(desc->instruction, s->instruction, sizeof(s->instruction));
    mdlg_copy(desc->content, s->content, sizeof(s->content));
    mdlg_copy(desc->footer, s->footer, sizeof(s->footer));
    mdlg_copy(desc->verification_text, s->verification, sizeof(s->verification));
    s->verification_checked = desc->verification_checked != 0 ? 1 : 0;
    mdlg_copy(desc->expanded_text, s->expanded_text, sizeof(s->expanded_text));
    mdlg_copy(desc->expanded_control_text != nullptr ? desc->expanded_control_text : "更少",
              s->expanded_control, sizeof(s->expanded_control));
    mdlg_copy(desc->collapsed_control_text != nullptr ? desc->collapsed_control_text : "更多",
              s->collapsed_control, sizeof(s->collapsed_control));
    s->common_buttons = desc->common_buttons;
    s->radio_count = desc->radio_count > 6 ? 6 : (desc->radio_count < 0 ? 0 : desc->radio_count);
    for (int32_t i = 0; i < s->radio_count; ++i) {
        mdlg_copy(desc->radios != nullptr ? desc->radios[i] : nullptr, s->radio_texts[i],
                  sizeof(s->radio_texts[i]));
    }
    s->radio_default = desc->radio_default;
    s->radio_index = desc->radio_default >= 0 && desc->radio_default < s->radio_count
                         ? desc->radio_default
                         : -1;
    mdlg_build_buttons(*s, *desc);
    // 使用 algui.hyperlink 处理正文链接的排版和命中。
    if (mdlg_content_has_markup(s->content)) {
        const alg_rect lr{0.0f, 0.0f, 10.0f, 10.0f};
        alg_widget link = algui_hyperlink_create(w, &lr, s->content);
        if (link != 0) {
            s->content_link = link;
            algui_hyperlink_on_activate(link, &mdlg_link_activated, alg_widget_to_user(w));
        }
    }
    // 调用方通过进度条控件更新进度。
    if (desc->show_progress != 0) {
        const alg_rect pr{0.0f, 0.0f, 10.0f, 12.0f};
        s->progress = alg_widget_create_ex(w, ALGUI_CLASS_PROGRESS_BAR, &pr);
    }
    (void)algui_message_dialog_resize_to_content(w);
    return w;
}

void ALG_CALL algui_message_dialog_on_result(alg_widget dialog, algui_message_dialog_fn fn,
                                             void* user) {
    MdlgState* s = mdlg_of(dialog);
    if (s == nullptr) return;
    s->on_result = fn;
    s->user = user;
}

void ALG_CALL algui_message_dialog_close(alg_widget dialog, int32_t button_id) {
    MdlgState* s = mdlg_of(dialog);
    if (s == nullptr) return;
    mdlg_finish(dialog, *s, button_id);      // button_id == 0 ⇒ 不发回调、直接关
}

int32_t ALG_CALL algui_message_dialog_verification_checked(alg_widget dialog) {
    MdlgState* s = mdlg_of(dialog);
    return s != nullptr ? s->verification_checked : 0;
}

int32_t ALG_CALL algui_message_dialog_set_verification_checked(alg_widget dialog, int32_t checked) {
    MdlgState* s = mdlg_of(dialog);
    if (s == nullptr || s->verification[0] == '\0') return 0;
    s->verification_checked = checked != 0 ? 1 : 0;
    alg_widget_invalidate(dialog);
    return 1;
}

int32_t ALG_CALL algui_message_dialog_radio_index(alg_widget dialog) {
    MdlgState* s = mdlg_of(dialog);
    return s != nullptr ? s->radio_index : -1;
}

int32_t ALG_CALL algui_message_dialog_set_radio_index(alg_widget dialog, int32_t index) {
    MdlgState* s = mdlg_of(dialog);
    if (s == nullptr) return 0;
    if (index < -1 || index >= s->radio_count) return 0;
    s->radio_index = index;
    alg_widget_invalidate(dialog);
    return 1;
}

int32_t ALG_CALL algui_message_dialog_button_count(alg_widget dialog) {
    MdlgState* s = mdlg_of(dialog);
    return s != nullptr ? s->button_count : 0;
}

int32_t ALG_CALL algui_message_dialog_button_id(alg_widget dialog, int32_t index) {
    MdlgState* s = mdlg_of(dialog);
    if (s == nullptr || index < 0 || index >= s->button_count) return 0;
    return s->buttons[index].id;
}

int32_t ALG_CALL algui_message_dialog_button_rect(alg_widget dialog, int32_t index,
                                                  alg_rect* out_rect) {
    MdlgState* s = mdlg_of(dialog);
    if (s == nullptr || out_rect == nullptr || index < 0 || index >= s->button_count) return 0;
    mdlg_layout(dialog, *s);
    *out_rect = alg_rect{s->buttons[index].x, s->button_band.y + 6.0f, s->buttons[index].w,
                         s->button_band.h - 12.0f};
    return 1;
}

int32_t ALG_CALL algui_message_dialog_hit_button(alg_widget dialog, float x, float y) {
    MdlgState* s = mdlg_of(dialog);
    if (s == nullptr) return -1;
    mdlg_layout(dialog, *s);
    for (int32_t i = 0; i < s->button_count; ++i) {
        const float bx = s->buttons[i].x;
        const float by = s->button_band.y + 6.0f;
        const float bw = s->buttons[i].w;
        const float bh = s->button_band.h - 12.0f;
        if (x >= bx && x <= bx + bw && y >= by && y <= by + bh) return i;
    }
    return -1;      // 勾选项和链接有独立的处理入口。
}

int32_t ALG_CALL algui_message_dialog_hover_button(alg_widget dialog) {
    MdlgState* s = mdlg_of(dialog);
    return s != nullptr ? s->hover_button : -1;
}

int32_t ALG_CALL algui_message_dialog_verification_rect(alg_widget dialog, alg_rect* out_rect) {
    MdlgState* s = mdlg_of(dialog);
    if (s == nullptr || out_rect == nullptr || s->verification[0] == '\0') return 0;
    mdlg_layout(dialog, *s);
    *out_rect = s->verification_rect;
    return 1;
}

int32_t ALG_CALL algui_message_dialog_expando_open(alg_widget dialog) {
    MdlgState* s = mdlg_of(dialog);
    return s != nullptr ? s->expando_open : 0;
}

int32_t ALG_CALL algui_message_dialog_set_expando_open(alg_widget dialog, int32_t open) {
    MdlgState* s = mdlg_of(dialog);
    if (s == nullptr || s->expanded_text[0] == '\0') return 0;
    const int32_t want = open != 0 ? 1 : 0;
    if (want == s->expando_open && s->expando_h == s->expando_to) return 1;
    s->expando_open = want;
    s->expando_from = s->expando_h;
    float row_h = mdlg_measure(dialog, "国").h;
    if (row_h <= 0.0f) row_h = 18.0f;
    s->expando_to = want != 0 ? row_h + 8.0f : 0.0f;      // 展开区目标高（一行 + 内边距）
    s->expando_elapsed = 0.0f;
    alg_widget_request_frame(dialog, 8.0f);
    alg_widget_invalidate(dialog);
    return 1;
}

alg_widget ALG_CALL algui_message_dialog_progress(alg_widget dialog) {
    MdlgState* s = mdlg_of(dialog);
    return s != 0 ? s->progress : 0;
}

int32_t ALG_CALL algui_message_dialog_resize_to_content(alg_widget dialog) {
    MdlgState* s = mdlg_of(dialog);
    if (s == nullptr) return 0;
    mdlg_layout(dialog, *s);
    // 子控件的边界使用窗口坐标。
    float px = 0.0f, py = 0.0f;
    if (alg_widget parent = alg_widget_parent(dialog)) {
        const alg_rect pb = alg_widget_get_bounds(parent);
        px = pb.x;
        py = pb.y;
    }
    const alg_rect want{px, py, s->need_w, s->need_h};
    alg_widget_set_bounds(dialog, &want);
    s->layout_ok = 0;                    // 尺寸变了 ⇒ 下一帧重算
    return 1;
}

int32_t algui_message_dialog_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_MESSAGE_DIALOG;
    cls.user_data_size = static_cast<uint32_t>(sizeof(MdlgState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &mdlg_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

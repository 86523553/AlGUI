#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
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

constexpr uint32_t kHyperlinkMagic   = 0x48594C4Bu;   // 'HYLK'
constexpr int32_t  kHyperlinkSegCap  = 16;            // 纯文本/链接交错，最多 8 个链接 + 9 段文本
constexpr int32_t  kHyperlinkTextCap = 240;
constexpr int32_t  kHyperlinkUrlCap  = 480;
constexpr int32_t  kHyperlinkMarkCap = 1024;

/// 纯文本段或链接段，使用内核提供的原始存储。
struct HyperlinkSeg {
    int32_t link;                     // 0 = 纯文本，1 = 链接
    int32_t ordinal;                  // 链接序号（= Win32 LITEM.iLink 的索引空间）；纯文本 = -1
    int32_t visited;                  // 只有链接有意义（LIS_VISITED）
    char    text[kHyperlinkTextCap];
    char    url[kHyperlinkUrlCap];
    float   x;                        // 局部横向起点（hyperlink_layout 填，唯一几何来源）
    float   w;
};

struct HyperlinkState {
    uint32_t     magic;
    int32_t      seg_count;
    int32_t      link_count;
    int32_t      hover_link;          // 悬停在哪个链接上（-1 = 不在任何链接上）
    int32_t      active_link;         // 按下时命中的那个（松开时比对，防"按下后拖出去"误触发）
    int32_t      focus_link;          // Tab 在链接之间移动
    int32_t      focused;
    float        text_h;              // 文本块高（量出来的，下划线/焦点框都读它）
    HyperlinkSeg segs[kHyperlinkSegCap];
    char         markup[kHyperlinkMarkCap];   // 原始标记（algui_hyperlink_text 读回）
    algui_hyperlink_fn on_activate;   // 激活回调
    void*              user;
};

HyperlinkState* hyperlink_of(alg_widget widget) {
    auto* s = static_cast<HyperlinkState*>(alg_widget_user_data(widget));
    if (s == nullptr || s->magic != kHyperlinkMagic) return nullptr;
    return s;
}

/// 解析 <a href="URL">显示文本</a>；非链接部分原样留成纯文本段。
/// 标记不完整时，从起始标签开始按纯文本显示。
void hyperlink_parse(HyperlinkState& s) {
    s.seg_count = 0;
    s.link_count = 0;
    const std::string_view src(s.markup);
    auto push = [&s](int32_t link, std::string_view text, std::string_view url) {
        if (s.seg_count >= kHyperlinkSegCap || text.empty()) return;
        HyperlinkSeg& seg = s.segs[s.seg_count];
        seg.link = link;
        seg.visited = 0;
        seg.x = 0.0f;
        seg.w = 0.0f;
        copy_fit(text, seg.text, sizeof(seg.text));
        copy_fit(url, seg.url, sizeof(seg.url));
        seg.ordinal = link != 0 ? s.link_count++ : -1;
        ++s.seg_count;
    };
    size_t i = 0;
    size_t plain_from = 0;
    while (i < src.size()) {
        const size_t a = src.find("<a ", i);
        if (a == std::string_view::npos) break;
        const size_t href = src.find("href=\"", a);
        if (href == std::string_view::npos) break;
        const size_t ub = href + 6;
        const size_t ue = src.find('"', ub);
        if (ue == std::string_view::npos) break;
        const size_t gt = src.find('>', ue);
        if (gt == std::string_view::npos) break;
        const size_t close = src.find("</a>", gt + 1);
        if (close == std::string_view::npos) break;
        push(0, src.substr(plain_from, a - plain_from), {});
        push(1, src.substr(gt + 1, close - gt - 1), src.substr(ub, ue - ub));
        i = close + 4;
        plain_from = i;
    }
    if (plain_from < src.size()) push(0, src.substr(plain_from), {});
    s.hover_link = -1;
    s.active_link = -1;
    s.focus_link = s.link_count > 0 ? 0 : -1;
}

/// 几何只有这一处：每个区段的横向区间 + 文本块高。
/// 绘制、命中（algui_hyperlink_hit）、取矩形（algui_hyperlink_link_rect）都读它。
/// 文本单行左对齐，垂直居中。
void hyperlink_layout(alg_widget self, HyperlinkState& s) {
    const alg_rect body = alg_widget_get_bounds(self);
    alg_window win = alg_widget_window(self);
    float x = 0.0f;
    float h = 0.0f;
    for (int32_t i = 0; i < s.seg_count; ++i) {
        HyperlinkSeg& seg = s.segs[i];
        alg_size sz{0.0f, 0.0f};
        if (win != 0) sz = alg_window_measure_text(win, self, seg.text, 100000.0f);
        seg.x = x;
        seg.w = sz.w;
        x += sz.w;
        if (sz.h > h) h = sz.h;
    }
    if (h <= 0.0f) h = body.h;        // 量不出来（无窗口/空文本）时退回控件高，至少不崩
    s.text_h = h;
}

/// 第 index 个链接在 segs 里的位置（-1 = 没有）
int32_t hyperlink_seg_of_link(const HyperlinkState& s, int32_t index) {
    if (index < 0) return -1;
    for (int32_t i = 0; i < s.seg_count; ++i) {
        if (s.segs[i].link != 0 && s.segs[i].ordinal == index) return i;
    }
    return -1;
}

// 先记录访问状态，再通知应用。
void hyperlink_activate(alg_widget self, HyperlinkState& s, int32_t index) {
    const int32_t seg_i = hyperlink_seg_of_link(s, index);
    if (seg_i < 0) return;
    if (style_num(self, ALGUI_STYLE_HYPERLINK_AUTO_VISITED, 1.0f) != 0.0f) {
        s.segs[seg_i].visited = 1;
    }
    alg_widget_invalidate(self);
    if (s.on_activate != nullptr) s.on_activate(self, index, s.segs[seg_i].url, s.user);
}

/// 链接当前该用什么颜色（悬停 > 访问过 > 常态；纯文本段用公共 color）
alg_color hyperlink_seg_color(alg_widget self, const HyperlinkState& s, const HyperlinkSeg& seg) {
    if (seg.link == 0) {
        return alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR, alg_color{34, 38, 43, 255},
                                      ALG_STYLE_ANY_STATE);
    }
    if (seg.ordinal == s.hover_link) {
        return alg_widget_style_color(self, ALGUI_STYLE_HYPERLINK_HOVER_COLOR,
                                      alg_color{0x5A, 0x9B, 0xEA, 255}, ALG_STYLE_ANY_STATE);
    }
    if (seg.visited != 0) {
        return alg_widget_style_color(self, ALGUI_STYLE_HYPERLINK_VISITED_COLOR,
                                      alg_color{0x7A, 0x5A, 0xC8, 255}, ALG_STYLE_ANY_STATE);
    }
    return alg_widget_style_color(self, ALGUI_STYLE_HYPERLINK_COLOR,
                                  alg_color{0x2E, 0x6E, 0xD0, 255}, ALG_STYLE_ANY_STATE);
}

int32_t ALG_CALL hyperlink_proc(alg_widget self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    auto* s = static_cast<HyperlinkState*>(alg_widget_user_data(self));
    if (s == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            s->magic = kHyperlinkMagic;
            s->seg_count = 0;
            s->link_count = 0;
            s->hover_link = -1;
            s->active_link = -1;
            s->focus_link = -1;
            s->focused = 0;
            s->text_h = 0.0f;
            s->markup[0] = '\0';
            s->on_activate = nullptr;
            s->user = nullptr;
            alg_widget_set_focusable(self, 1);
            hyperlink_parse(*s);
            return 1;

        case ALG_WE_POINTER_MOVE: {
            const int32_t hit = algui_hyperlink_hit(self, info->x, info->y);
            if (hit != s->hover_link) {
                s->hover_link = hit;
                alg_widget_invalidate(self);
            }
            return hit >= 0 ? 1 : 0;
        }

        case ALG_WE_POINTER_LEAVE:
            if (s->hover_link >= 0) {
                s->hover_link = -1;
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_DOWN: {
            const int32_t hit = algui_hyperlink_hit(self, info->x, info->y);
            s->active_link = hit;
            if (hit >= 0) {
                alg_widget_set_focus(self);          // 点击链接获取焦点
                alg_widget_invalidate(self);
            }
            return hit >= 0 ? 1 : 0;
        }

        case ALG_WE_POINTER_UP: {
            const int32_t hit = algui_hyperlink_hit(self, info->x, info->y);
            const int32_t was = s->active_link;
            s->active_link = -1;
            // 按下与松开必须在同一个链接上（拖出去再松不触发）
            if (hit >= 0 && hit == was) {
                hyperlink_activate(self, *s, hit);
                return 1;
            }
            return 0;
        }

        case ALG_WE_KEY_DOWN: {
            if (s->link_count <= 0) return 0;
            switch (info->key) {
                case ALG_KEY_ENTER:
                    // 用回车激活当前链接。
                    hyperlink_activate(self, *s, s->focus_link >= 0 ? s->focus_link : 0);
                    return 1;
                case ALG_KEY_TAB: {
                    // 先在控件内的链接之间移动焦点，再交给外层焦点导航。
                    const int32_t dir = info->shift != 0 ? -1 : 1;
                    const int32_t next = s->focus_link + dir;
                    if (next < 0 || next >= s->link_count) return 0;
                    s->focus_link = next;
                    alg_widget_invalidate(self);
                    return 1;
                }
                default:
                    return 0;
            }
        }

        case ALG_WE_FOCUS_IN:
            s->focused = 1;
            if (s->focus_link < 0 && s->link_count > 0) s->focus_link = 0;
            alg_widget_invalidate(self);
            return 0;

        case ALG_WE_FOCUS_OUT:
            s->focused = 0;
            alg_widget_invalidate(self);
            return 0;

        case ALG_WE_CURSOR_QUERY: {
            // 指针仅在可点击的文字上方显示为手形。
            return algui_hyperlink_hit(self, info->x, info->y) >= 0 ? ALG_CURSOR_HAND : -1;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            hyperlink_layout(self, *s);
            const alg_rect body = alg_widget_get_bounds(self);
            // 绘制前将局部位置平移到窗口坐标。
            const float ox = body.x;
            const float oy = body.y;
            const int32_t underline = static_cast<int32_t>(
                style_num(self, ALGUI_STYLE_HYPERLINK_UNDERLINE, 1.0f));
            const float top = (body.h - s->text_h) * 0.5f;      // 垂直居中（局部）
            for (int32_t i = 0; i < s->seg_count; ++i) {
                const HyperlinkSeg& seg = s->segs[i];
                const alg_rect r{ox + seg.x, oy + top, seg.w, s->text_h};
                const alg_color c = hyperlink_seg_color(self, *s, seg);
                if (seg.text[0] != '\0' && seg.w > 0.0f) {
                    alg_canvas_draw_text(canvas, self, seg.text, &r, c, ALG_ALIGN_LEFT,
                                         ALG_VALIGN_MIDDLE);
                }
                if (seg.link == 0) continue;
                const bool want = underline == 1 || (underline == 2 && seg.ordinal == s->hover_link);
                if (want) {
                    // 将下划线对齐到整数像素，避免出现模糊边缘。
                    const float uy = std::floor(oy + top + s->text_h) - 1.0f;
                    const alg_rect line{ox + seg.x, uy, seg.w, 1.0f};
                    if (line.w > 0.0f) alg_canvas_fill_rect(canvas, &line, c);
                }
                // 焦点框只覆盖当前链接。
                if (s->focused != 0 && seg.ordinal == s->focus_link) {
                    const alg_rect ring{ox + seg.x - 1.0f, oy + top - 1.0f, seg.w + 2.0f,
                                        s->text_h + 2.0f};
                    alg_canvas_stroke_round_rect(canvas, &ring, 0.0f, c, 1.0f);
                }
            }
            return 1;
        }

        default:
            return 0;
    }
}

}  // namespace

} // namespace

// 超链接标签的公共 ABI

alg_widget ALG_CALL algui_hyperlink_create(alg_widget parent, const alg_rect* rect,
                                            const char* markup_utf8) {
    alg_widget w = alg_widget_create_ex(parent, ALGUI_CLASS_HYPERLINK, rect);
    if (w != 0 && markup_utf8 != 0) {
        algui_hyperlink_set_text(w, markup_utf8);   // alg_widget_set_text 不会通知控件 ⇒ 自己来
    }
    return w;
}

int32_t ALG_CALL algui_hyperlink_set_text(alg_widget widget, const char* markup_utf8) {
    HyperlinkState* s = hyperlink_of(widget);
    if (s == nullptr || markup_utf8 == nullptr) return 0;
    copy_fit(std::string_view(markup_utf8), s->markup, sizeof(s->markup));
    alg_widget_set_text(widget, s->markup);        // 让通用取文本/JSON 也能拿到
    hyperlink_parse(*s);
    alg_widget_invalidate(widget);
    return 1;
}

const char* ALG_CALL algui_hyperlink_text(alg_widget widget) {
    HyperlinkState* s = hyperlink_of(widget);
    return s != nullptr ? s->markup : nullptr;
}

int32_t ALG_CALL algui_hyperlink_link_count(alg_widget widget) {
    HyperlinkState* s = hyperlink_of(widget);
    return s != nullptr ? s->link_count : 0;
}

const char* ALG_CALL algui_hyperlink_link_url(alg_widget widget, int32_t index) {
    HyperlinkState* s = hyperlink_of(widget);
    if (s == nullptr) return nullptr;
    const int32_t i = hyperlink_seg_of_link(*s, index);
    return i >= 0 ? s->segs[i].url : nullptr;
}

const char* ALG_CALL algui_hyperlink_link_text(alg_widget widget, int32_t index) {
    HyperlinkState* s = hyperlink_of(widget);
    if (s == nullptr) return nullptr;
    const int32_t i = hyperlink_seg_of_link(*s, index);
    return i >= 0 ? s->segs[i].text : nullptr;
}

int32_t ALG_CALL algui_hyperlink_link_rect(alg_widget widget, int32_t index, alg_rect* out_rect) {
    HyperlinkState* s = hyperlink_of(widget);
    if (s == nullptr || out_rect == nullptr) return 0;
    const int32_t i = hyperlink_seg_of_link(*s, index);
    if (i < 0) return 0;
    hyperlink_layout(widget, *s);
    const alg_rect body = alg_widget_get_bounds(widget);
    const float top = (body.h - s->text_h) * 0.5f;
    *out_rect = alg_rect{s->segs[i].x, top, s->segs[i].w, s->text_h};
    return 1;
}

int32_t ALG_CALL algui_hyperlink_hit(alg_widget widget, float x, float y) {
    HyperlinkState* s = hyperlink_of(widget);
    if (s == nullptr) return -1;
    hyperlink_layout(widget, *s);
    const alg_rect body = alg_widget_get_bounds(widget);
    const float top = (body.h - s->text_h) * 0.5f;
    if (y < top || y > top + s->text_h) return -1;      // 竖着没落在文本块上
    for (int32_t i = 0; i < s->seg_count; ++i) {
        const HyperlinkSeg& seg = s->segs[i];
        if (seg.link == 0) continue;
        if (x >= seg.x && x < seg.x + seg.w) return seg.ordinal;
    }
    return -1;
}

int32_t ALG_CALL algui_hyperlink_is_visited(alg_widget widget, int32_t index) {
    HyperlinkState* s = hyperlink_of(widget);
    if (s == nullptr) return 0;
    const int32_t i = hyperlink_seg_of_link(*s, index);
    return i >= 0 ? s->segs[i].visited : 0;
}

int32_t ALG_CALL algui_hyperlink_set_visited(alg_widget widget, int32_t index, int32_t visited) {
    HyperlinkState* s = hyperlink_of(widget);
    if (s == nullptr) return 0;
    const int32_t i = hyperlink_seg_of_link(*s, index);
    if (i < 0) return 0;
    s->segs[i].visited = visited != 0 ? 1 : 0;
    alg_widget_invalidate(widget);
    return 1;
}

int32_t ALG_CALL algui_hyperlink_set_visited_all(alg_widget widget, int32_t visited) {
    HyperlinkState* s = hyperlink_of(widget);
    if (s == nullptr) return 0;
    int32_t n = 0;
    for (int32_t i = 0; i < s->seg_count; ++i) {
        if (s->segs[i].link == 0) continue;
        s->segs[i].visited = visited != 0 ? 1 : 0;
        ++n;
    }
    if (n > 0) alg_widget_invalidate(widget);
    return n;
}

int32_t ALG_CALL algui_hyperlink_hover_link(alg_widget widget) {
    HyperlinkState* s = hyperlink_of(widget);
    return s != nullptr ? s->hover_link : -1;
}

int32_t ALG_CALL algui_hyperlink_focus_link(alg_widget widget) {
    HyperlinkState* s = hyperlink_of(widget);
    return s != nullptr ? s->focus_link : -1;
}

void ALG_CALL algui_hyperlink_on_activate(alg_widget widget, algui_hyperlink_fn fn, void* user) {
    HyperlinkState* s = hyperlink_of(widget);
    if (s == nullptr) return;
    s->on_activate = fn;
    s->user = user;
}

int32_t algui_hyperlink_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_HYPERLINK;
    cls.user_data_size = static_cast<uint32_t>(sizeof(HyperlinkState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &hyperlink_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

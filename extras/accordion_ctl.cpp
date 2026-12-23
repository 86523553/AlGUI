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

// 手风琴和单项展开侧栏。
constexpr uint32_t kAccordionMagic = 0x41434352u;   // 'ACCR'

constexpr int32_t kAccordionGroupCap = 32;          ///< 分组数上限（超出加不进去）
constexpr int32_t kAccordionTitleCap = 128;         ///< 标题字节上限，按完整字符簇截断

struct AccordionGroup {
    char        title[kAccordionTitleCap];
    alg_widget content;      ///< 内容控件（可为空 = 这一组没有内容）
    float       content_h;    ///< 内容的目标高；0 = 吃掉剩余空间（侧栏用法）
    float       progress;     ///< 展开进度 0..1（动画里就是它）
    int32_t     expanded;     ///< 目标状态（逻辑值；is_expanded 回答的是它，不是 progress）
    float       y;            ///< 组顶（控件局部坐标，accordion_layout 结算）
    float       h;            ///< 组高（= 头高 + 内容当前高）
    float       content_y;    ///< 内容区顶
    float       content_shown;///< 内容区当前高
};

struct AccordionState {
    uint32_t         magic = 0;
    int32_t          count = 0;
    int32_t          selected = -1;   ///< 键盘游标（也是焦点环画在哪一组）
    int32_t          hot = -1;        ///< 悬停的分组
    int32_t          pressed = -1;    ///< 按下的分组
    int32_t          animating = 0;   ///< 还有分组在动 ⇒ TICK 要下一帧
    int32_t          focused = 0;     ///< FOCUS_IN/OUT 维护（焦点环与键盘都看它）
    algui_accordion_fn on_change = nullptr;
    void*            user = nullptr;
    AccordionGroup   groups[kAccordionGroupCap];
};

AccordionState* accordion_of(alg_widget widget) {
    return static_cast<AccordionState*>(state_of(widget, kAccordionMagic));
}

int32_t accordion_group_cap() { return kAccordionGroupCap; }

/// 内容区目标高：content_h > 0 就用它；0 = 吃掉剩余空间（= 控件总高 − 全部组头 − 其它已展开固定组）。
/// 单选模式下收起组与展开组共享目标高度，按动画结束时的位置计算剩余空间。
float accordion_target_content_h(alg_widget self, const AccordionState& s, int32_t index,
                                 float header_h) {
    const AccordionGroup& g = s.groups[index];
    if (g.content_h > 0.0f) return g.content_h;
    const alg_rect body = alg_widget_get_bounds(self);
    float used = static_cast<float>(s.count) * header_h;
    int32_t flex_expanded = 0;
    for (int32_t i = 0; i < s.count; ++i) {
        if (s.groups[i].content_h > 0.0f) {
            if (s.groups[i].expanded != 0) used += s.groups[i].content_h;
        } else if (s.groups[i].expanded != 0) {
            ++flex_expanded;
        }
    }
    const float room = body.h - used;
    if (room <= 0.0f) return 0.0f;
    const int32_t denom = (flex_expanded > 1 && g.expanded != 0) ? flex_expanded : 1;
    return room / static_cast<float>(denom);
}

/// 几何只算一处：把每个分组的 y / 高 / 头 / 内容矩形结算一遍（幂等，绘制与命中都调它）。
/// 顺便把内容控件摆到内容区、并让它跟着展开进度显隐 —— 收起（高度 0）时不可见，
/// 于是内核的绘制/命中/推帧全都自动跳过它（不需要额外判据）。
void accordion_layout(alg_widget self, AccordionState& s) {
    const alg_rect body = alg_widget_get_bounds(self);
    const float header_h = style_num(self, ALGUI_STYLE_ACCORDION_HEADER_H, 30.0f);
    float y = 0.0f;
    for (int32_t i = 0; i < s.count; ++i) {
        AccordionGroup& g = s.groups[i];
        const float target = accordion_target_content_h(self, s, i, header_h);
        // 进度线性增长，仅在计算可见高度时应用缓动。
        const float eased = alg_easing_eval(ALG_EASE_IN_OUT_CUBIC,
                                            clamp_float(g.progress, 0.0f, 1.0f));
        g.content_shown = target * eased;
        g.y = y;
        g.h = header_h + g.content_shown;
        g.content_y = y + header_h;
        if (g.content != 0) {
            // 子控件的位置采用窗口坐标，需要加上容器原点。
            const alg_rect cr{body.x, body.y + g.content_y, body.w, g.content_shown};
            alg_widget_set_bounds(g.content, &cr);
            alg_widget_set_visible(g.content, g.content_shown > 0.5f ? 1 : 0);
        }
        y += g.h;
    }
}

/// 设置目标状态，fire 控制是否触发回调。
void accordion_apply(alg_widget self, AccordionState& s, int32_t index, int32_t expanded,
                     bool fire) {
    if (index < 0 || index >= s.count) return;
    const int32_t before = s.groups[index].expanded;
    s.groups[index].expanded = expanded != 0 ? 1 : 0;
    if (expanded != 0 && style_num(self, ALGUI_STYLE_ACCORDION_SINGLE, 0.0f) != 0.0f) {
        // 单选模式只通知新展开的组。
        for (int32_t i = 0; i < s.count; ++i) {
            if (i != index) s.groups[i].expanded = 0;
        }
    }
    for (int32_t i = 0; i < s.count; ++i) {
        if (s.groups[i].progress != static_cast<float>(s.groups[i].expanded)) {
            s.animating = 1;
            alg_widget_request_frame(self, 8.0f);
            break;
        }
    }
    alg_widget_invalidate(self);
    if (fire && s.on_change != nullptr && before != s.groups[index].expanded) {
        s.on_change(self, index, s.groups[index].expanded, s.user);
    }
}

int32_t ALG_CALL accordion_proc(alg_widget self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    auto* s = static_cast<AccordionState*>(alg_widget_user_data(self));
    if (s == nullptr) return 0;

    switch (event) {
        case ALG_WE_INIT:
            s->magic = kAccordionMagic;
            s->count = 0;
            s->selected = -1;
            s->hot = -1;
            s->pressed = -1;
            s->animating = 0;
            s->on_change = nullptr;
            s->user = nullptr;
            // 动画期间将子控件裁在容器内。
            alg_widget_set_clip_children(self, 1);
            return 1;

        case ALG_WE_POINTER_MOVE: {
            const int32_t hit = algui_accordion_hit(self, info->x, info->y);
            if (hit != s->hot) {
                s->hot = hit;
                alg_widget_invalidate(self);
            }
            return hit >= 0 ? 1 : 0;
        }

        case ALG_WE_POINTER_LEAVE:
            if (s->hot >= 0) {
                s->hot = -1;
                alg_widget_invalidate(self);
            }
            return 0;

        case ALG_WE_POINTER_DOWN: {
            // 点击标题行的任意位置切换折叠状态。
            const int32_t hit = algui_accordion_hit(self, info->x, info->y);
            s->pressed = hit;
            if (hit >= 0) {
                s->selected = hit;
                accordion_apply(self, *s, hit, s->groups[hit].expanded == 0 ? 1 : 0, true);
                return 1;
            }
            return 0;
        }

        case ALG_WE_POINTER_UP:
            s->pressed = -1;
            return 0;

        case ALG_WE_FOCUS_IN:
            s->focused = 1;
            if (s->selected < 0 && s->count > 0) s->selected = 0;
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_FOCUS_OUT:
            s->focused = 0;
            alg_widget_invalidate(self);
            return 0;

        case ALG_WE_KEY_DOWN: {
            if (s->count <= 0) return 0;
            if (s->selected < 0) s->selected = 0;
            int32_t next = s->selected;
            switch (info->key) {
                case ALG_KEY_UP:    next = s->selected - 1; break;
                case ALG_KEY_DOWN:  next = s->selected + 1; break;
                case ALG_KEY_HOME:  next = 0; break;
                case ALG_KEY_END:   next = s->count - 1; break;
                case ALG_KEY_LEFT:
                    accordion_apply(self, *s, s->selected, 0, true);
                    return 1;
                case ALG_KEY_RIGHT:
                    accordion_apply(self, *s, s->selected, 1, true);
                    return 1;
                case ALG_KEY_SPACE:
                case ALG_KEY_ENTER:
                    accordion_apply(self, *s, s->selected,
                                    s->groups[s->selected].expanded == 0 ? 1 : 0, true);
                    return 1;
                default:
                    return 0;
            }
            if (next < 0) next = 0;
            if (next > s->count - 1) next = s->count - 1;
            if (next != s->selected) {
                s->selected = next;
                alg_widget_invalidate(self);
            }
            return 1;
        }

        case ALG_WE_TICK: {
            const float ms = style_num(self, ALGUI_STYLE_ACCORDION_ANIM_MS, 220.0f);
            const float step = (ms > 1.0f) ? (info->delta / ms) : 1.0f;
            int32_t moving = 0;
            for (int32_t i = 0; i < s->count; ++i) {
                AccordionGroup& g = s->groups[i];
                const float target = static_cast<float>(g.expanded);
                if (g.progress == target) continue;
                g.progress = (g.progress < target) ? clamp_float(g.progress + step, 0.0f, target)
                                                   : clamp_float(g.progress - step, target, 1.0f);
                if (g.progress != target) moving = 1;
            }
            // 帧回调只更新进度，避免在回调中重复请求重绘。
            s->animating = moving;
            return moving;
        }

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            if (s->animating == 0) {
                for (int32_t i = 0; i < s->count; ++i) {
                    if (s->groups[i].progress != static_cast<float>(s->groups[i].expanded)) {
                        s->animating = 1;
                        alg_widget_request_frame(self, 8.0f);
                        break;
                    }
                }
            }
            accordion_layout(self, *s);

            const alg_rect body = alg_widget_get_bounds(self);
            const float header_h = style_num(self, ALGUI_STYLE_ACCORDION_HEADER_H, 30.0f);
            const int32_t indicator = static_cast<int32_t>(
                style_num(self, ALGUI_STYLE_ACCORDION_INDICATOR, 0.0f) + 0.5f);
            const int32_t slot = edit_slot(self);
            const alg_color line_c = alg_widget_style_color(self, ALGUI_STYLE_ACCORDION_LINE_COLOR,
                                                            alg_color{0, 0, 0, 0},
                                                            ALG_STYLE_ANY_STATE);
            const alg_color head_bg = alg_widget_style_color(self, ALGUI_STYLE_ACCORDION_HEADER_BG,
                                                             alg_color{0, 0, 0, 0},
                                                             ALG_STYLE_ANY_STATE);
            const alg_color text_c = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR,
                                                            alg_color{34, 38, 43, 255}, slot);
            const alg_color ind_c = alg_widget_style_color(
                self, ALGUI_STYLE_ACCORDION_INDICATOR_COLOR, alg_color{110, 118, 133, 255},
                ALG_STYLE_ANY_STATE);
            const alg_color content_bg = alg_widget_style_color(
                self, ALGUI_STYLE_ACCORDION_CONTENT_BG, alg_color{0, 0, 0, 0}, ALG_STYLE_ANY_STATE);
            const float radius = style_num(self, ALG_STYLE_BORDER_RADIUS, 0.0f);
            const float pad_x = style_num(self, ALG_STYLE_PADDING_X, 12.0f);

            for (int32_t i = 0; i < s->count; ++i) {
                const AccordionGroup& g = s->groups[i];
                // 绘制使用窗口坐标，指针命中使用控件局部坐标。
                const float ox = body.x;
                const float oy = body.y;
                const alg_rect head{ox, oy + g.y, body.w, header_h};
                // 内容底：高度已经是缓动后的（accordion_layout 里算的），这里直接用，
                // 仅对高度应用一次缓动，避免缩放文字。
                const alg_rect content{ox, oy + g.content_y, body.w, g.content_shown};
                if (content_bg.a != 0 && content.h > 0.0f) {
                    alg_canvas_fill_rect(canvas, &content, content_bg);
                }
                // 头底色：常态用属性、悬停/选中用状态档（与其它控件一套规矩）
                const alg_color hb = alg_widget_style_color(
                    self, ALGUI_STYLE_ACCORDION_HEADER_BG, head_bg,
                    i == s->hot ? ALG_STATE_HOVER : (i == s->selected ? ALG_STATE_FOCUSED
                                                                     : ALG_STATE_NORMAL));
                if (hb.a != 0) alg_canvas_fill_rect(canvas, &head, hb);

                const float ind_cx = pad_x + 6.0f;
                const float ind_cy = g.y + header_h * 0.5f;
                const float cx = ox + ind_cx;
                const float cy = oy + ind_cy;
                const float r = 5.0f;
                if (indicator == 0) {
                    // 十字线宽取 2 像素，保证整数坐标两侧覆盖均匀。
                    const alg_rect hbar{cx - r, cy - 1.0f, r * 2.0f, 2.0f};
                    alg_canvas_fill_rect(canvas, &hbar, ind_c);
                    if (g.expanded == 0) {
                        const alg_rect vbar{cx - 1.0f, cy - r, 2.0f, r * 2.0f};
                        alg_canvas_fill_rect(canvas, &vbar, ind_c);
                    }
                } else {
                    // 展开 = ▼（三点在上、尖朝下）；收起 = ▶（三点在左、尖朝右）
                    alg_point tri[3];
                    if (g.expanded != 0) {
                        tri[0] = alg_point{cx - r, cy - r * 0.6f};
                        tri[1] = alg_point{cx + r, cy - r * 0.6f};
                        tri[2] = alg_point{cx, cy + r * 0.8f};
                    } else {
                        tri[0] = alg_point{cx - r * 0.6f, cy - r};
                        tri[1] = alg_point{cx - r * 0.6f, cy + r};
                        tri[2] = alg_point{cx + r * 0.8f, cy};
                    }
                    alg_canvas_fill_polygon(canvas, tri, 3, ind_c);
                }

                // 标题（指示器右边）
                const alg_rect title{ox + ind_cx + r + 8.0f, oy + g.y,
                                     body.w - (ind_cx + r + 8.0f) - pad_x, header_h};
                if (g.title[0] != '\0' && title.w > 0.0f) {
                    alg_canvas_draw_text(canvas, self, g.title, &title, text_c, ALG_ALIGN_LEFT,
                                         ALG_VALIGN_MIDDLE);
                }
                // 分组头之间的分隔线（默认透明 = 不画）
                if (line_c.a != 0 && i + 1 < s->count) {
                    const alg_rect ln{ox + pad_x, oy + g.y + g.h - 1.0f, body.w - pad_x * 2.0f, 1.0f};
                    alg_canvas_fill_rect(canvas, &ln, line_c);
                }
                // 在键盘焦点所在标题内侧绘制焦点框。
                if (s->focused != 0 && i == s->selected) {
                    const alg_rect ring{ox + 1.0f, oy + g.y + 1.0f, body.w - 2.0f, header_h - 2.0f};
                    alg_canvas_stroke_round_rect(canvas, &ring, radius,
                                                 alg_widget_style_color(
                                                     self, ALGUI_STYLE_ACCORDION_INDICATOR_COLOR,
                                                     alg_color{64, 112, 200, 255},
                                                     ALG_STYLE_ANY_STATE),
                                                 1.0f);
                }
            }
            return 1;
        }

        default:
            return 0;
    }
}

} // namespace

alg_widget ALG_CALL algui_accordion_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_ACCORDION, rect);
}

int32_t ALG_CALL algui_accordion_add_group(alg_widget widget, const char* title_utf8,
                                           alg_widget content) {
    auto* s = accordion_of(widget);
    if (s == nullptr || s->count >= kAccordionGroupCap) return -1;
    AccordionGroup& g = s->groups[s->count];
    g.content = content;
    g.content_h = 0.0f;
    g.progress = 0.0f;
    g.expanded = 0;
    g.y = g.h = g.content_y = g.content_shown = 0.0f;
    g.title[0] = '\0';
    if (content != 0) {
        // 内容高 = 控件当时的矩形高；高度为 0 ⇒ 吃掉剩余空间（侧栏用法）
        const alg_rect cr = alg_widget_get_bounds(content);
        g.content_h = cr.h > 0.5f ? cr.h : 0.0f;
        alg_widget_set_visible(content, 0);       // 先收起：展开进度从 0 开始
    }
    if (title_utf8 != nullptr) {
        // 按完整字符簇截断。
        int32_t n = 0;
        while (title_utf8[n] != '\0' && n < kAccordionTitleCap - 1) {
            const unsigned char c = static_cast<unsigned char>(title_utf8[n]);
            int32_t len = 1;
            if ((c & 0xE0u) == 0xC0u) len = 2;
            else if ((c & 0xF0u) == 0xE0u) len = 3;
            else if ((c & 0xF8u) == 0xF0u) len = 4;
            if (n + len > kAccordionTitleCap - 1) break;
            for (int32_t k = 0; k < len; ++k) g.title[n + k] = title_utf8[n + k];
            n += len;
        }
        g.title[n] = '\0';
    }
    ++s->count;
    if (s->selected < 0) s->selected = 0;
    alg_widget_invalidate(widget);
    return s->count - 1;
}

int32_t ALG_CALL algui_accordion_remove_group(alg_widget widget, int32_t index) {
    auto* s = accordion_of(widget);
    if (s == nullptr || index < 0 || index >= s->count) return 0;
    // 内容控件不销毁：手风琴只是借别人的孩子用（父子关系归调用方）。
    // 但要从摆放里摘出去：把它藏起来，免得它留在原地当"幽灵内容"。
    if (s->groups[index].content != 0) {
        alg_widget_set_visible(s->groups[index].content, 0);
    }
    for (int32_t i = index; i + 1 < s->count; ++i) s->groups[i] = s->groups[i + 1];
    --s->count;
    if (s->selected >= s->count) s->selected = s->count - 1;
    if (s->hot >= s->count) s->hot = -1;
    alg_widget_invalidate(widget);
    return 1;
}

void ALG_CALL algui_accordion_clear(alg_widget widget) {
    auto* s = accordion_of(widget);
    if (s == nullptr) return;
    for (int32_t i = 0; i < s->count; ++i) {
        if (s->groups[i].content != 0) alg_widget_set_visible(s->groups[i].content, 0);
    }
    s->count = 0;
    s->selected = -1;
    s->hot = -1;
    alg_widget_invalidate(widget);
}

int32_t ALG_CALL algui_accordion_group_count(alg_widget widget) {
    const auto* s = accordion_of(widget);
    return s != nullptr ? s->count : 0;
}

int32_t ALG_CALL algui_accordion_set_title(alg_widget widget, int32_t index,
                                           const char* title_utf8) {
    auto* s = accordion_of(widget);
    if (s == nullptr || index < 0 || index >= s->count) return 0;
    AccordionGroup& g = s->groups[index];
    g.title[0] = '\0';
    if (title_utf8 == nullptr) {
        alg_widget_invalidate(widget);
        return 1;
    }
    int32_t n = 0;
    while (title_utf8[n] != '\0' && n < kAccordionTitleCap - 1) {
        const unsigned char c = static_cast<unsigned char>(title_utf8[n]);
        int32_t len = 1;
        if ((c & 0xE0u) == 0xC0u) len = 2;
        else if ((c & 0xF0u) == 0xE0u) len = 3;
        else if ((c & 0xF8u) == 0xF0u) len = 4;
        if (n + len > kAccordionTitleCap - 1) break;
        for (int32_t k = 0; k < len; ++k) g.title[n + k] = title_utf8[n + k];
        n += len;
    }
    g.title[n] = '\0';
    alg_widget_invalidate(widget);
    return 1;
}

const char* ALG_CALL algui_accordion_title(alg_widget widget, int32_t index) {
    const auto* s = accordion_of(widget);
    if (s == nullptr || index < 0 || index >= s->count) return nullptr;
    return s->groups[index].title;
}

int32_t ALG_CALL algui_accordion_is_expanded(alg_widget widget, int32_t index) {
    const auto* s = accordion_of(widget);
    if (s == nullptr || index < 0 || index >= s->count) return 0;
    return s->groups[index].expanded;
}

int32_t ALG_CALL algui_accordion_set_expanded(alg_widget widget, int32_t index,
                                              int32_t expanded) {
    auto* s = accordion_of(widget);
    if (s == nullptr || index < 0 || index >= s->count) return 0;
    accordion_apply(widget, *s, index, expanded, true);
    return 1;
}

void ALG_CALL algui_accordion_expand_all(alg_widget widget) {
    auto* s = accordion_of(widget);
    if (s == nullptr) return;
    // 单项展开模式最多保留一个展开项。
    if (style_num(widget, ALGUI_STYLE_ACCORDION_SINGLE, 0.0f) != 0.0f) {
        if (s->count > 0) accordion_apply(widget, *s, s->count - 1, 1, true);
        return;
    }
    for (int32_t i = 0; i < s->count; ++i) accordion_apply(widget, *s, i, 1, true);
}

void ALG_CALL algui_accordion_collapse_all(alg_widget widget) {
    auto* s = accordion_of(widget);
    if (s == nullptr) return;
    for (int32_t i = 0; i < s->count; ++i) accordion_apply(widget, *s, i, 0, true);
}

int32_t ALG_CALL algui_accordion_selected(alg_widget widget) {
    const auto* s = accordion_of(widget);
    return s != nullptr ? s->selected : -1;
}

int32_t ALG_CALL algui_accordion_set_selected(alg_widget widget, int32_t index) {
    auto* s = accordion_of(widget);
    if (s == nullptr) return 0;
    if (s->count == 0) {
        s->selected = -1;
        return 0;
    }
    if (index < 0) index = 0;
    if (index >= s->count) index = s->count - 1;
    if (s->selected != index) {
        s->selected = index;
        alg_widget_invalidate(widget);
    }
    return 1;
}

int32_t ALG_CALL algui_accordion_group_rect(alg_widget widget, int32_t index,
                                            alg_rect* out_rect) {
    auto* s = accordion_of(widget);
    if (s == nullptr || out_rect == nullptr || index < 0 || index >= s->count) return 0;
    accordion_layout(widget, *s);
    *out_rect = alg_rect{0.0f, s->groups[index].y, alg_widget_get_bounds(widget).w,
                         s->groups[index].h};
    return 1;
}

int32_t ALG_CALL algui_accordion_header_rect(alg_widget widget, int32_t index,
                                             alg_rect* out_rect) {
    auto* s = accordion_of(widget);
    if (s == nullptr || out_rect == nullptr || index < 0 || index >= s->count) return 0;
    accordion_layout(widget, *s);
    const float header_h = style_num(widget, ALGUI_STYLE_ACCORDION_HEADER_H, 30.0f);
    *out_rect = alg_rect{0.0f, s->groups[index].y, alg_widget_get_bounds(widget).w, header_h};
    return 1;
}

int32_t ALG_CALL algui_accordion_content_rect(alg_widget widget, int32_t index,
                                              alg_rect* out_rect) {
    auto* s = accordion_of(widget);
    if (s == nullptr || out_rect == nullptr || index < 0 || index >= s->count) return 0;
    accordion_layout(widget, *s);
    *out_rect = alg_rect{0.0f, s->groups[index].content_y, alg_widget_get_bounds(widget).w,
                         s->groups[index].content_shown};
    return s->groups[index].content_shown > 0.5f ? 1 : 0;
}

int32_t ALG_CALL algui_accordion_hit(alg_widget widget, float x, float y) {
    auto* s = accordion_of(widget);
    if (s == nullptr) return -1;
    accordion_layout(widget, *s);
    for (int32_t i = 0; i < s->count; ++i) {
        const AccordionGroup& g = s->groups[i];
        // 头与内容都算这一组：滚轮/点击要能沿父链上浮到"这一组"
        if (y >= g.y && y < g.y + g.h) return i;
    }
    return -1;
}

void ALG_CALL algui_accordion_on_change(alg_widget widget, algui_accordion_fn fn, void* user) {
    auto* s = accordion_of(widget);
    if (s == nullptr) return;
    s->on_change = fn;
    s->user = user;
}

int32_t algui_accordion_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_ACCORDION;
    cls.user_data_size = static_cast<uint32_t>(sizeof(AccordionState));
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &accordion_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

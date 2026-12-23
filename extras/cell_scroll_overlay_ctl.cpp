#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>

namespace {

constexpr uint32_t kCellTipMagic     = 0x43544950u; // 'CTIP'
constexpr uint32_t kScrollBadgeMagic = 0x53424447u; // 'SBDG'

/// 脱离画布上下文时的 UTF-8 宽估算（CJK ≈ 1.0em, ASCII ≈ 0.56em）
float estimate_utf8_width(const char* text, float font_size) {
    if (text == nullptr) return 0.0f;
    float w = 0.0f;
    const size_t n = std::strlen(text);
    size_t i = 0;
    while (i < n) {
        const unsigned char b = static_cast<unsigned char>(text[i]);
        if (b < 0x80u) {
            w += font_size * 0.56f;
            i += 1;
        } else {
            size_t len = ((b & 0xE0u) == 0xC0u) ? 2 : (((b & 0xF0u) == 0xE0u) ? 3 : 4);
            w += font_size * 1.02f;
            i += std::min(len, n - i);
        }
    }
    return w;
}

// 一、单元格原地溢出浮层 (algui.cell_tip)
struct CellTipState {
    uint32_t    magic   = 0;
    bool        shown   = false;
    alg_rect    anchor{};
    std::string text;
    float       font_size = 11.5f;
};

CellTipState* cell_tip_of(alg_widget w) {
    return static_cast<CellTipState*>(state_of(w, kCellTipMagic));
}

int32_t ALG_CALL cell_tip_proc(alg_widget self, int32_t event,
                               const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) CellTipState{};
        s->magic = kCellTipMagic;
        alg_widget_set_visible(self, 0);
        return 1;
    }
    auto* s = static_cast<CellTipState*>(raw);
    if (s->magic != kCellTipMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~CellTipState();
        return 1;
    }

    const alg_rect b = alg_widget_get_bounds(self);
    switch (event) {
        case ALG_WE_PAINT: {
            if (!s->shown || info->canvas == nullptr || s->text.empty()) return 0;
            alg_canvas* cv = info->canvas;
            // 用画布精确测量并微调渲染宽度，保持起点与单元格原位像素对齐
            const alg_size ms = alg_canvas_measure_text(cv, self, s->text.c_str(), 10000.0f);
            const float pad_x = 7.0f;
            const float draw_w = std::max(b.w, std::min(ms.w + pad_x * 2.0f + 4.0f, 480.0f));
            const alg_rect box{b.x, b.y, draw_w, b.h};

            // 阴影偏移 2px。
            const alg_rect sh{box.x + 2.0f, box.y + 2.0f, box.w, box.h};
            alg_canvas_fill_round_rect(cv, &sh, 4.0f, alg_color{18, 28, 48, 34});
            // 暖白悬浮卡片 + 主题蓝细边
            alg_canvas_fill_round_rect(cv, &box, 4.0f, alg_color{255, 254, 246, 252});
            alg_canvas_stroke_round_rect(cv, &box, 4.0f, alg_color{66, 128, 218, 220}, 1.2f);
            // 左侧 2.5px 强调色条（一眼区分普通单元格）
            const alg_rect bar{box.x + 1.0f, box.y + 3.0f, 2.5f, std::max(0.0f, box.h - 6.0f)};
            alg_canvas_fill_round_rect(cv, &bar, 1.2f, alg_color{52, 120, 224, 255});

            const alg_rect tr{box.x + pad_x, box.y + 1.0f,
                              std::max(0.0f, box.w - pad_x * 2.0f),
                              std::max(0.0f, box.h - 2.0f)};
            alg_canvas_draw_text_sized(cv, self, s->text.c_str(), &tr,
                                       alg_color{28, 36, 52, 255}, ALG_ALIGN_LEFT,
                                       ALG_VALIGN_MIDDLE, s->font_size);
            return 1;
        }
        case ALG_WE_POINTER_LEAVE:
        case ALG_WE_POINTER_DOWN: {
            s->shown = false;
            alg_widget_set_visible(self, 0);
            alg_widget_invalidate(self);
            return 1;
        }
        default:
            return 0;
    }
}

// 二、滚动条悬浮页码/位置胶囊 (algui.scroll_badge)
struct ScrollBadgeState {
    uint32_t    magic = 0;
    bool        shown = false;
    int32_t     side  = ALGUI_BADGE_SIDE_LEFT;
    std::string text;
};

ScrollBadgeState* scroll_badge_of(alg_widget w) {
    return static_cast<ScrollBadgeState*>(state_of(w, kScrollBadgeMagic));
}

int32_t ALG_CALL scroll_badge_proc(alg_widget self, int32_t event,
                                   const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    if (event == ALG_WE_INIT) {
        auto* s = new (raw) ScrollBadgeState{};
        s->magic = kScrollBadgeMagic;
        alg_widget_set_visible(self, 0);
        return 1;
    }
    auto* s = static_cast<ScrollBadgeState*>(raw);
    if (s->magic != kScrollBadgeMagic) return 0;
    if (event == ALG_WE_DESTROY) {
        s->~ScrollBadgeState();
        return 1;
    }

    if (event == ALG_WE_PAINT) {
        if (!s->shown || info->canvas == nullptr || s->text.empty()) return 0;
        alg_canvas* cv = info->canvas;
        const alg_rect b = alg_widget_get_bounds(self);
        const float beak = 6.0f;

        alg_rect pill = b;
        if (s->side == ALGUI_BADGE_SIDE_LEFT)  pill.w = std::max(12.0f, b.w - beak);
        if (s->side == ALGUI_BADGE_SIDE_RIGHT) { pill.x += beak; pill.w = std::max(12.0f, b.w - beak); }
        if (s->side == ALGUI_BADGE_SIDE_ABOVE) pill.h = std::max(12.0f, b.h - beak);
        if (s->side == ALGUI_BADGE_SIDE_BELOW) { pill.y += beak; pill.h = std::max(12.0f, b.h - beak); }

        const float rad = std::min(pill.h * 0.45f, 11.0f);
        const alg_color bg{30, 41, 59, 238};
        const alg_color border{71, 85, 105, 255};
        const alg_color shadow{15, 23, 42, 48};

        // 投影 + 深色现代胶囊底板
        const alg_rect sh{pill.x + 1.5f, pill.y + 2.0f, pill.w, pill.h};
        alg_canvas_fill_round_rect(cv, &sh, rad, shadow);
        alg_canvas_fill_round_rect(cv, &pill, rad, bg);
        alg_canvas_stroke_round_rect(cv, &pill, rad, border, 1.0f);

        // 指向滑块的尖角小三角
        alg_point tri[3]{};
        if (s->side == ALGUI_BADGE_SIDE_LEFT) {
            const float cy = pill.y + pill.h * 0.5f;
            tri[0] = {pill.x + pill.w + beak, cy};
            tri[1] = {pill.x + pill.w - 1.0f, cy - 5.0f};
            tri[2] = {pill.x + pill.w - 1.0f, cy + 5.0f};
        } else if (s->side == ALGUI_BADGE_SIDE_RIGHT) {
            const float cy = pill.y + pill.h * 0.5f;
            tri[0] = {pill.x - beak, cy};
            tri[1] = {pill.x + 1.0f, cy - 5.0f};
            tri[2] = {pill.x + 1.0f, cy + 5.0f};
        } else if (s->side == ALGUI_BADGE_SIDE_ABOVE) {
            const float cx = pill.x + pill.w * 0.5f;
            tri[0] = {cx, pill.y + pill.h + beak};
            tri[1] = {cx - 5.0f, pill.y + pill.h - 1.0f};
            tri[2] = {cx + 5.0f, pill.y + pill.h - 1.0f};
        } else {
            const float cx = pill.x + pill.w * 0.5f;
            tri[0] = {cx, pill.y - beak};
            tri[1] = {cx - 5.0f, pill.y + 1.0f};
            tri[2] = {cx + 5.0f, pill.y + 1.0f};
        }
        alg_canvas_fill_polygon(cv, tri, 3, bg);

        alg_canvas_draw_text_sized(cv, self, s->text.c_str(), &pill,
                                   alg_color{248, 250, 252, 255}, ALG_ALIGN_CENTER,
                                   ALG_VALIGN_MIDDLE, 11.0f);
        return 1;
    }
    return 0;
}

} // namespace

int32_t algui_cell_tip_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_CELL_TIP;
    cls.user_data_size = sizeof(CellTipState);
    cls.flags = 0; // 纯展示浮层，不抢鼠标焦点
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &cell_tip_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

int32_t algui_scroll_badge_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SCROLL_BADGE;
    cls.user_data_size = sizeof(ScrollBadgeState);
    cls.flags = 0;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &scroll_badge_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

extern "C" {

alg_widget ALG_CALL algui_cell_tip_create(alg_widget parent) {
    const alg_rect r{0.0f, 0.0f, 1.0f, 1.0f};
    return alg_widget_create_ex(parent, ALGUI_CLASS_CELL_TIP, &r);
}

void ALG_CALL algui_cell_tip_show(alg_widget tip, const alg_rect* anchor_rect,
                                  const char* text_utf8) {
    auto* s = cell_tip_of(tip);
    if (s == nullptr || anchor_rect == nullptr || text_utf8 == nullptr || !*text_utf8) {
        algui_cell_tip_hide(tip);
        return;
    }
    s->anchor = *anchor_rect;
    s->text = text_utf8;
    s->shown = true;

    const float est_w = estimate_utf8_width(text_utf8, s->font_size) + 22.0f;
    const float w = std::max(anchor_rect->w + 8.0f, std::min(est_w, 460.0f));
    const float h = std::max(anchor_rect->h, 24.0f);

    // 转成父容器局部坐标
    alg_rect parent_b{};
    if (alg_widget p = alg_widget_parent(tip); p != 0) parent_b = alg_widget_get_bounds(p);
    float lx = anchor_rect->x - parent_b.x;
    float ly = anchor_rect->y - parent_b.y;
    if (parent_b.w > 0.0f && lx + w > parent_b.w - 4.0f) {
        lx = std::max(2.0f, parent_b.w - w - 4.0f);
    }
    const alg_rect nb{lx, ly, w, h};
    alg_widget_set_bounds(tip, &nb);
    alg_widget_set_visible(tip, 1);
    alg_widget_invalidate(tip);
}

int32_t ALG_CALL algui_cell_tip_show_if_overflow(alg_widget tip, alg_widget /*owner*/,
                                                 const alg_rect* anchor_rect,
                                                 const char* text_utf8, float pad_x) {
    auto* s = cell_tip_of(tip);
    if (s == nullptr || anchor_rect == nullptr || text_utf8 == nullptr || !*text_utf8) {
        algui_cell_tip_hide(tip);
        return 0;
    }
    const float avail = anchor_rect->w - pad_x * 2.0f;
    const float est_w = estimate_utf8_width(text_utf8, s->font_size);
    if (est_w > avail + 1.0f) {
        algui_cell_tip_show(tip, anchor_rect, text_utf8);
        return 1;
    }
    algui_cell_tip_hide(tip);
    return 0;
}

void ALG_CALL algui_cell_tip_hide(alg_widget tip) {
    auto* s = cell_tip_of(tip);
    if (s == nullptr) return;
    if (s->shown) {
        s->shown = false;
        alg_widget_set_visible(tip, 0);
        alg_widget_invalidate(tip);
    }
}

int32_t ALG_CALL algui_cell_tip_is_visible(alg_widget tip) {
    auto* s = cell_tip_of(tip);
    return (s != nullptr && s->shown) ? 1 : 0;
}

alg_widget ALG_CALL algui_scroll_badge_create(alg_widget parent) {
    const alg_rect r{0.0f, 0.0f, 1.0f, 1.0f};
    return alg_widget_create_ex(parent, ALGUI_CLASS_SCROLL_BADGE, &r);
}

void ALG_CALL algui_scroll_badge_update(alg_widget badge, const alg_rect* thumb_rect,
                                        const char* text_utf8, int32_t side, int32_t visible) {
    auto* s = scroll_badge_of(badge);
    if (s == nullptr) return;
    if (!visible || thumb_rect == nullptr || text_utf8 == nullptr || !*text_utf8) {
        algui_scroll_badge_hide(badge);
        return;
    }
    s->side = side;
    s->text = text_utf8;
    s->shown = true;

    const float beak = 6.0f;
    const float gap = 4.0f;
    const float pill_w = std::max(54.0f, estimate_utf8_width(text_utf8, 11.0f) + 20.0f);
    const float pill_h = 24.0f;
    const float bw = (side == ALGUI_BADGE_SIDE_LEFT || side == ALGUI_BADGE_SIDE_RIGHT)
                         ? (pill_w + beak)
                         : pill_w;
    const float bh = (side == ALGUI_BADGE_SIDE_ABOVE || side == ALGUI_BADGE_SIDE_BELOW)
                         ? (pill_h + beak)
                         : pill_h;

    alg_rect parent_b{};
    if (alg_widget p = alg_widget_parent(badge); p != 0) parent_b = alg_widget_get_bounds(p);

    float wx = thumb_rect->x;
    float wy = thumb_rect->y;
    if (side == ALGUI_BADGE_SIDE_LEFT) {
        wx = thumb_rect->x - gap - bw;
        wy = thumb_rect->y + (thumb_rect->h - bh) * 0.5f;
    } else if (side == ALGUI_BADGE_SIDE_RIGHT) {
        wx = thumb_rect->x + thumb_rect->w + gap;
        wy = thumb_rect->y + (thumb_rect->h - bh) * 0.5f;
    } else if (side == ALGUI_BADGE_SIDE_ABOVE) {
        wx = thumb_rect->x + (thumb_rect->w - bw) * 0.5f;
        wy = thumb_rect->y - gap - bh;
    } else {
        wx = thumb_rect->x + (thumb_rect->w - bw) * 0.5f;
        wy = thumb_rect->y + thumb_rect->h + gap;
    }
    const alg_rect nb{wx - parent_b.x, wy - parent_b.y, bw, bh};
    alg_widget_set_bounds(badge, &nb);
    alg_widget_set_visible(badge, 1);
    alg_widget_invalidate(badge);
}

void ALG_CALL algui_scroll_badge_hide(alg_widget badge) {
    auto* s = scroll_badge_of(badge);
    if (s == nullptr) return;
    if (s->shown) {
        s->shown = false;
        alg_widget_set_visible(badge, 0);
        alg_widget_invalidate(badge);
    }
}

int32_t ALG_CALL algui_scroll_badge_is_visible(alg_widget badge) {
    auto* s = scroll_badge_of(badge);
    return (s != nullptr && s->shown) ? 1 : 0;
}

} // extern "C"

#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"

#include <algorithm>
#include <cstdint>
#include <mutex>
#include <new>
#include <string>

namespace {

constexpr uint32_t kPaintBoxMagic = 0x50424F58u; // 'PBOX'
constexpr int32_t  kEventSlotMax  = 8;

struct PaintBoxState {
    uint32_t magic = 0;

    algui_paint_box_paint_fn   paint_cb     = nullptr;
    void*                      paint_user   = nullptr;
    algui_paint_box_tick_fn    tick_cb      = nullptr;
    void*                      tick_user    = nullptr;
    algui_paint_box_pointer_fn pointer_cb   = nullptr;
    void*                      pointer_user = nullptr;

    alg_click_fn event_cb[kEventSlotMax]{};
    void*        event_user[kEventSlotMax]{};

    bool tracking_contact = false;
    std::string placeholder;

    mutable std::mutex            ptr_mtx;
    algui_paint_box_pointer_state ptr{};
};

PaintBoxState* pbox_of(alg_widget widget) {
    return static_cast<PaintBoxState*>(state_of(widget, kPaintBoxMagic));
}

alg_color pbox_color(alg_widget self, const char* key, alg_color fallback) {
    return alg_widget_style_color(self, key, fallback, alg_widget_get_state(self));
}

void draw_placeholder_grid(alg_canvas* cv, alg_widget self, const alg_rect& body,
                           const std::string& label, float radius) {
    const alg_color bg = pbox_color(self, ALG_STYLE_BACKGROUND, alg_color{248, 250, 252, 255});
    const alg_color bd = pbox_color(self, ALG_STYLE_BORDER_COLOR, alg_color{203, 213, 225, 255});
    const float     bw = style_num(self, ALG_STYLE_BORDER_WIDTH, 1.0f);

    if (bg.a > 0) {
        if (radius > 0.5f) {
            alg_canvas_fill_round_rect(cv, &body, radius, bg);
        } else {
            alg_canvas_fill_rect(cv, &body, bg);
        }
    }

    if (radius > 0.5f) {
        alg_canvas_push_clip_round_rect(cv, &body, radius);
    } else {
        alg_canvas_push_clip_rect(cv, &body);
    }

    const bool dark = (static_cast<int>(bg.r) + static_cast<int>(bg.g) + static_cast<int>(bg.b)) < 360;
    const alg_color dot = dark ? alg_color{148, 163, 184, 52} : alg_color{100, 116, 139, 44};
    constexpr float kStep = 18.0f;
    for (float y = body.y + kStep; y < body.y + body.h - 2.0f; y += kStep) {
        for (float x = body.x + kStep; x < body.x + body.w - 2.0f; x += kStep) {
            const alg_rect dr{x - 1.0f, y - 1.0f, 2.0f, 2.0f};
            alg_canvas_fill_rect(cv, &dr, dot);
        }
    }

    const char* title = nullptr;
    if (!label.empty()) {
        title = label.c_str();
    } else if (const char* t = alg_widget_get_text(self); t && *t) {
        title = t;
    } else {
        title = "PaintBox";
    }
    const alg_color tc = pbox_color(self, ALG_STYLE_TEXT_COLOR,
                                    dark ? alg_color{148, 163, 184, 210}
                                         : alg_color{100, 116, 139, 210});
    alg_canvas_draw_text_sized(cv, self, title, &body, tc,
                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 12.0f);
    alg_canvas_pop_clip(cv);

    if (bd.a > 0 && bw > 0.0f) {
        if (radius > 0.5f) {
            alg_canvas_stroke_round_rect(cv, &body, radius, bd, bw);
        } else {
            alg_canvas_stroke_rect(cv, &body, bd, bw);
        }
    }
}

void fire_pointer_event(alg_widget self, PaintBoxState& s, int32_t kind,
                        float x, float y, uint32_t buttons, float wheel_delta) {
    if (s.pointer_cb) {
        s.pointer_cb(self, kind, x, y, buttons, wheel_delta, s.pointer_user);
    }
    if (kind > 0 && kind < kEventSlotMax && s.event_cb[kind]) {
        s.event_cb[kind](self, s.event_user[kind]);
    }
}

int32_t ALG_CALL paint_box_proc(alg_widget self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (!raw) return 0;

    if (event == ALG_WE_INIT) {
        auto* s = new (raw) PaintBoxState();
        s->magic = kPaintBoxMagic;
        return 1;
    }
    auto* s = static_cast<PaintBoxState*>(raw);
    if (s->magic != kPaintBoxMagic) return 0;

    if (event == ALG_WE_DESTROY) {
        s->magic = 0;
        s->~PaintBoxState();
        return 1;
    }

    // A canvas with a move handler tracks the original contact, including
    // drags. Leave tap-only canvases to the parent scroll/gesture router.
    if (event == ALG_WE_CONTACT_DOWN) {
        if (!s->event_cb[ALGUI_PBOX_PTR_MOVE]) return 0;
        s->tracking_contact = true;
        event = ALG_WE_POINTER_DOWN;
    } else if (s->tracking_contact) {
        if (event == ALG_WE_CONTACT_MOVE) event = ALG_WE_POINTER_MOVE;
        if (event == ALG_WE_CONTACT_UP || event == ALG_WE_CONTACT_CANCEL) {
            s->tracking_contact = false;
            event = event == ALG_WE_CONTACT_UP ? ALG_WE_POINTER_UP : ALG_WE_POINTER_LEAVE;
        }
    }
    switch (event) {
        case ALG_WE_PAINT: {
            if (!info || !info->canvas) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            if (body.w <= 0.5f || body.h <= 0.5f) return 1;
            const float radius = std::max(0.0f, style_num(self, ALG_STYLE_BORDER_RADIUS, 0.0f));

            if (!s->paint_cb) {
                draw_placeholder_grid(info->canvas, self, body, s->placeholder, radius);
                return 1;
            }

            const alg_color bg = pbox_color(self, ALG_STYLE_BACKGROUND, alg_color{0, 0, 0, 0});
            const alg_color bd = pbox_color(self, ALG_STYLE_BORDER_COLOR, alg_color{0, 0, 0, 0});
            const float     bw = style_num(self, ALG_STYLE_BORDER_WIDTH, 0.0f);

            if (bg.a > 0) {
                if (radius > 0.5f) {
                    alg_canvas_fill_round_rect(info->canvas, &body, radius, bg);
                } else {
                    alg_canvas_fill_rect(info->canvas, &body, bg);
                }
            }

            if (radius > 0.5f) {
                alg_canvas_push_clip_round_rect(info->canvas, &body, radius);
            } else {
                alg_canvas_push_clip_rect(info->canvas, &body);
            }
            alg_canvas_push_translation(info->canvas, body.x, body.y);
            s->paint_cb(self, info->canvas, body.w, body.h, s->paint_user);
            alg_canvas_pop_translation(info->canvas);
            alg_canvas_pop_clip(info->canvas);

            if (bd.a > 0 && bw > 0.0f) {
                if (radius > 0.5f) {
                    alg_canvas_stroke_round_rect(info->canvas, &body, radius, bd, bw);
                } else {
                    alg_canvas_stroke_rect(info->canvas, &body, bd, bw);
                }
            }
            return 1;
        }

        case ALG_WE_TICK: {
            if (!s->tick_cb || !info) return 0;
            return s->tick_cb(self, info->delta, s->tick_user);
        }

        case ALG_WE_POINTER_DOWN: {
            if (!info) return 0;
            {
                std::lock_guard<std::mutex> lk(s->ptr_mtx);
                s->ptr.x = info->x;
                s->ptr.y = info->y;
                s->ptr.buttons = info->buttons ? info->buttons : ALG_MOUSE_BUTTON_LEFT;
                s->ptr.pressed = 1;
                s->ptr.hovered = 1;
            }
            fire_pointer_event(self, *s, ALGUI_PBOX_PTR_DOWN,
                               info->x, info->y,
                               info->buttons ? info->buttons : ALG_MOUSE_BUTTON_LEFT, 0.0f);
            return 1;
        }

        case ALG_WE_POINTER_UP: {
            if (!info) return 0;
            {
                std::lock_guard<std::mutex> lk(s->ptr_mtx);
                s->ptr.x = info->x;
                s->ptr.y = info->y;
                s->ptr.buttons = info->buttons;
                s->ptr.pressed = 0;
            }
            fire_pointer_event(self, *s, ALGUI_PBOX_PTR_UP,
                               info->x, info->y, info->buttons, 0.0f);
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            if (!info) return 0;
            {
                std::lock_guard<std::mutex> lk(s->ptr_mtx);
                s->ptr.x = info->x;
                s->ptr.y = info->y;
                s->ptr.buttons = info->buttons;
                s->ptr.hovered = 1;
            }
            fire_pointer_event(self, *s, ALGUI_PBOX_PTR_MOVE,
                               info->x, info->y, info->buttons, 0.0f);
            return 1;
        }

        case ALG_WE_POINTER_LEAVE: {
            float lx = 0.0f;
            float ly = 0.0f;
            {
                std::lock_guard<std::mutex> lk(s->ptr_mtx);
                s->ptr.hovered = 0;
                s->ptr.pressed = 0;
                lx = s->ptr.x;
                ly = s->ptr.y;
            }
            fire_pointer_event(self, *s, ALGUI_PBOX_PTR_LEAVE, lx, ly, 0u, 0.0f);
            return 1;
        }

        case ALG_WE_WHEEL: {
            if (!info) return 0;
            {
                std::lock_guard<std::mutex> lk(s->ptr_mtx);
                s->ptr.x = info->x;
                s->ptr.y = info->y;
                s->ptr.wheel_delta = info->delta;
                s->ptr.hovered = 1;
            }
            fire_pointer_event(self, *s, ALGUI_PBOX_PTR_WHEEL,
                               info->x, info->y, info->buttons, info->delta);
            return 1;
        }

        case ALG_WE_DOUBLE_CLICK: {
            if (!info) return 0;
            fire_pointer_event(self, *s, ALGUI_PBOX_PTR_DOUBLE_CLICK,
                               info->x, info->y,
                               info->buttons ? info->buttons : ALG_MOUSE_BUTTON_LEFT, 0.0f);
            return 1;
        }

        case ALG_WE_POINTER_DOWN_RIGHT: {
            if (!info) return 0;
            {
                std::lock_guard<std::mutex> lk(s->ptr_mtx);
                s->ptr.x = info->x;
                s->ptr.y = info->y;
                s->ptr.buttons = info->buttons ? info->buttons : ALG_MOUSE_BUTTON_RIGHT;
                s->ptr.hovered = 1;
            }
            fire_pointer_event(self, *s, ALGUI_PBOX_PTR_RIGHT_DOWN,
                               info->x, info->y,
                               info->buttons ? info->buttons : ALG_MOUSE_BUTTON_RIGHT, 0.0f);
            return 1;
        }

        default:
            return 0;
    }
}

} // namespace

int32_t algui_paint_box_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_PAINT_BOX;
    cls.user_data_size = sizeof(PaintBoxState);
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &paint_box_proc;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

extern "C" {

alg_widget ALG_CALL algui_paint_box_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_PAINT_BOX, rect);
}

void ALG_CALL algui_paint_box_set_paint_cb(alg_widget widget,
                                           algui_paint_box_paint_fn fn, void* user) {
    if (auto* s = pbox_of(widget)) {
        s->paint_cb = fn;
        s->paint_user = user;
        alg_widget_invalidate(widget);
    }
}

void ALG_CALL algui_paint_box_set_tick_cb(alg_widget widget,
                                          algui_paint_box_tick_fn fn, void* user) {
    if (auto* s = pbox_of(widget)) {
        s->tick_cb = fn;
        s->tick_user = user;
    }
}

void ALG_CALL algui_paint_box_set_pointer_cb(alg_widget widget,
                                             algui_paint_box_pointer_fn fn, void* user) {
    if (auto* s = pbox_of(widget)) {
        s->pointer_cb = fn;
        s->pointer_user = user;
    }
}

void ALG_CALL algui_paint_box_set_event_cb(alg_widget widget, int32_t event_kind,
                                           alg_click_fn fn, void* user) {
    auto* s = pbox_of(widget);
    if (!s || event_kind <= 0 || event_kind >= kEventSlotMax) return;
    s->event_cb[event_kind] = fn;
    s->event_user[event_kind] = user;
}

int32_t ALG_CALL algui_paint_box_pointer_state_get(alg_widget widget,
                                                   algui_paint_box_pointer_state* out_state) {
    auto* s = pbox_of(widget);
    if (!s || !out_state) return 0;
    std::lock_guard<std::mutex> lk(s->ptr_mtx);
    *out_state = s->ptr;
    return 1;
}

void ALG_CALL algui_paint_box_set_placeholder(alg_widget widget, const char* text_utf8) {
    if (auto* s = pbox_of(widget)) {
        s->placeholder = text_utf8 ? text_utf8 : "";
        alg_widget_invalidate(widget);
    }
}

} // extern "C"

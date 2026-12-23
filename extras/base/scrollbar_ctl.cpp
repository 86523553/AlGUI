#include <algui/algui_extras.h>

#include "../extras_components.h"
#include "../shared/viewport.h"
#include "../shared/widget_access.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

namespace {
using namespace algui::extras;

constexpr uint32_t kMagic = 0x53424152u;
struct Scrollbar {
    uint32_t magic = kMagic;
    Viewport own;
    Viewport* host = nullptr;
    bool vertical = true;
    algui_scrollbar_draw_fn draw = nullptr;
    void* draw_user = nullptr;
    algui_scrollbar_change_fn change = nullptr;
    void* change_user = nullptr;
    alg_widget badge = 0;
    algui_scrollbar_badge_fn badge_fn = nullptr;
    void* badge_user = nullptr;
    bool badge_pinned = false;

    float value() const {
        const Viewport& vp = host ? *host : own;
        return vertical ? vp.y : vp.x;
    }
};

Scrollbar* state(alg_widget widget) {
    auto* raw = static_cast<Scrollbar*>(algui_instance_data_of_class(widget, ALGUI_CLASS_SCROLLBAR));
    return raw && raw->magic == kMagic ? raw : nullptr;
}

float nonnegative(float value) {
    return std::isfinite(value) && value > 0 ? value : 0.0f;
}

void notify(alg_widget self, Scrollbar& s, float old) {
    const float now = s.value();
    if (now != old && s.change) s.change(self, now, s.change_user);
}

void set_value(Scrollbar& s, float value) {
    (s.vertical ? s.own.y : s.own.x) = nonnegative(value);
    s.own.clamp();
    s.own.poke();
}

void apply_geometry(Scrollbar& s, const alg_rect& bounds) {
    auto& vp = s.own;
    const float cross = s.vertical ? bounds.w : bounds.h;
    vp.bar_w = nonnegative(cross);
}

void sync_badge(alg_widget self, Scrollbar& s) {
    if (s.badge == 0) return;
    auto& vp = s.host ? *s.host : s.own;
    const bool show = (vp.dragging != 0) || s.badge_pinned;
    if (!show) {
        algui_scroll_badge_hide(s.badge);
        return;
    }
    const alg_rect bounds = alg_widget_get_bounds(self);
    const alg_rect body{0.0f, 0.0f, bounds.w, bounds.h};
    apply_geometry(s, bounds);
    alg_rect track{}, thumb{};
    vp.bar_geometry(s.vertical, body, &track, &thumb);
    const alg_rect win_thumb{bounds.x + thumb.x, bounds.y + thumb.y, thumb.w, thumb.h};
    const float val = s.value();
    const float max_v = s.vertical ? vp.max_y() : vp.max_x();
    char buf[96]{};
    if (s.badge_fn) {
        s.badge_fn(self, val, max_v, buf, static_cast<int32_t>(sizeof(buf)), s.badge_user);
    } else {
        const float page = s.vertical ? vp.view_h : vp.view_w;
        const int32_t total_pages = page > 1.0f ? static_cast<int32_t>(std::ceil((max_v + page) / page)) : 1;
        const int32_t cur_page = page > 1.0f ? (static_cast<int32_t>(val / page) + 1) : 1;
        std::snprintf(buf, sizeof(buf), "第 %d / %d 页", cur_page, total_pages < 1 ? 1 : total_pages);
    }
    algui_scroll_badge_update(s.badge, &win_thumb, buf,
                              s.vertical ? ALGUI_BADGE_SIDE_LEFT : ALGUI_BADGE_SIDE_ABOVE, 1);
}

int32_t ALG_CALL scrollbar_proc(alg_widget self, int32_t event,
                                 const alg_widget_event_info* info, void*) {
    if (event == ALG_WE_INIT) {
        auto raw = alg_widget_user_data(self);
        if (!raw) return 0;
        auto* s = new (raw) Scrollbar{};
        s->own.bars[0] = s->own.bars[1] = self;
        s->own.fixed_thickness = true;
        s->own.pad = 0;
        s->own.view_h = 10;
        s->own.content_h = 110;
        return 1;
    }
    auto* s = state(self);
    if (!s || s->host) return 0;
    auto& vp = s->own;
    const bool vertical = s->vertical;
    const alg_rect bounds = alg_widget_get_bounds(self);
    const alg_rect body{0, 0, bounds.w, bounds.h};
    apply_geometry(*s, bounds);
    if (event == ALG_WE_PAINT) {
        if (!info->canvas) return 0;
        alg_canvas_push_clip_rect(info->canvas, &bounds);
        vp.paint_bar(info->canvas, vertical, bounds, {128, 140, 158, 255});
        alg_canvas_pop_clip(info->canvas);
        return 1;
    }
    const float old = s->value();
    switch (event) {
        case ALG_WE_POINTER_DOWN: {
            alg_rect thumb{};
            const auto hit = vp.hit_bar(vertical, body, info->x, info->y, &thumb);
            if (hit == kVpHitNone) return 0;
            const float pos = vertical ? info->y : info->x;
            if (hit == kVpHitThumb) vp.begin_drag(vertical ? 1 : 2, pos);
            else if (hit == kVpHitTrack)
                vp.press_track(vertical, pos < (vertical ? thumb.y : thumb.x) ? -1 : 1);
            else vp.press_arrow(vertical, hit == kVpHitArrowBack ? -1 : 1);
            break;
        }
        case ALG_WE_POINTER_MOVE:
            vp.set_hot(vp.in_bar_zone(vertical, body, info->x, info->y));
            if (vp.dragging) vp.drag_to(vertical, body, vertical ? info->y : info->x);
            break;
        case ALG_WE_POINTER_LEAVE:
            vp.set_hot(false);
            break;
        case ALG_WE_POINTER_UP:
            vp.dragging = 0;
            vp.release_bar_press();
            break;
        case ALG_WE_WHEEL: {
            vp.wheel(algui::extras::wheel_delta(info->delta, info->alt, info->ctrl), vp.step, !vertical);
            if (s->value() == old) return 0;
            break;
        }
        case ALG_WE_KEY_DOWN:
            switch (info->key) {
                case ALG_KEY_HOME:      set_value(*s, 0); break;
                case ALG_KEY_END:       set_value(*s, vertical ? vp.max_y() : vp.max_x()); break;
                case ALG_KEY_UP:
                case ALG_KEY_LEFT:      set_value(*s, old - vp.step); break;
                case ALG_KEY_DOWN:
                case ALG_KEY_RIGHT:     set_value(*s, old + vp.step); break;
                case ALG_KEY_PAGE_UP:   vp.page(vertical, -1); break;
                case ALG_KEY_PAGE_DOWN: vp.page(vertical, 1); break;
                default: return 0;
            }
            break;
        case ALG_WE_TICK: {
            const bool busy = vp.tick(info->delta);
            notify(self, *s, old);
            return busy || (vp.mode(vertical) == kVpBarAuto && vp.alpha(vertical) > 0.02f);
        }
        default: return 0;
    }
    alg_widget_request_frame(self, 16.0f);
    alg_widget_invalidate(self);
    notify(self, *s, old);
    sync_badge(self, *s);
    return 1;
}
} // namespace

namespace algui::extras {
alg_widget bind_scrollbar(alg_widget owner, Viewport& vp, bool vertical) {
    auto& bar = vp.bars[vertical ? 0 : 1];
    if (state(bar)) return bar;
    const auto engine = alg_widget_engine(owner);
    if (!engine || (!algui_widget_class_registered(engine, ALGUI_CLASS_SCROLLBAR) &&
                    !algui_scrollbar_register(engine))) return 0;
    const alg_rect rect{};
    bar = alg_widget_create_ex(owner, ALGUI_CLASS_SCROLLBAR, &rect);
    if (auto* s = state(bar)) {
        s->host = &vp;
        s->vertical = vertical;
        alg_widget_set_visible(bar, 0);
        alg_widget_set_focusable(bar, 0);
        algui_scrollbar_invalidate_owner(bar);
    }
    return bar;
}

bool is_hosted_scrollbar(alg_widget widget) {
    auto* s = state(widget);
    return s && s->host;
}

bool scrollbar_draw_override(alg_widget bar, alg_canvas* canvas, int32_t part,
                             const alg_rect& rect, int32_t state_id, float alpha) {
    auto* s = state(bar);
    return s && s->draw && s->draw(bar, canvas, part, &rect, state_id, alpha, s->draw_user) != 0;
}
} // namespace algui::extras

int32_t algui_scrollbar_register(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_SCROLLBAR;
    cls.user_data_size = sizeof(Scrollbar);
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = scrollbar_proc;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

alg_widget ALG_CALL algui_scrollbar_from_host(alg_widget host, int vertical) {
    return algui_create_host_bar(host, vertical != 0);
}

void ALG_CALL algui_scrollbar_set_vertical(alg_widget bar, int vertical) {
    auto* s = state(bar);
    if (!s || s->host || s->vertical == (vertical != 0)) return;
    auto& vp = s->own;
    s->vertical = vertical != 0;
    const float x = vp.x, view_x = vp.view_w, content_x = vp.content_w;
    vp.x = vp.y; vp.y = x;
    vp.set_view(vp.view_h, view_x);
    vp.set_content(vp.content_h, content_x);
    vp.dragging = 0;
    vp.release_bar_press();
    alg_widget_invalidate(bar);
}

void ALG_CALL algui_scrollbar_set_range(alg_widget bar, float max, float page, float step) {
    auto* s = state(bar);
    if (!s || s->host) return;
    const float old = s->value();
    auto& vp = s->own;
    const float visible = nonnegative(page);
    const float total = visible + nonnegative(max);
    vp.set_view(s->vertical ? 0 : visible, s->vertical ? visible : 0);
    vp.set_content(s->vertical ? 0 : total, s->vertical ? total : 0);
    vp.step = nonnegative(step);
    vp.clamp();
    alg_widget_invalidate(bar);
    notify(bar, *s, old);
}

void ALG_CALL algui_scrollbar_set_value(alg_widget bar, float value) {
    auto* s = state(bar);
    if (!s || s->host) return;
    const float old = s->value();
    set_value(*s, value);
    alg_widget_invalidate(bar);
    notify(bar, *s, old);
}

float ALG_CALL algui_scrollbar_value(alg_widget bar) {
    auto* s = state(bar);
    return s ? s->value() : 0;
}

void ALG_CALL algui_scrollbar_on_change(alg_widget bar, algui_scrollbar_change_fn fn, void* user) {
    if (auto* s = state(bar); s && !s->host) {
        s->change = fn;
        s->change_user = user;
    }
}

void ALG_CALL algui_scrollbar_on_draw(alg_widget bar, algui_scrollbar_draw_fn fn, void* user) {
    if (auto* s = state(bar)) {
        s->draw = fn;
        s->draw_user = user;
        alg_widget_invalidate(bar);
    }
}

void ALG_CALL algui_scrollbar_set_badge_host(alg_widget bar, alg_widget badge,
                                             algui_scrollbar_badge_fn fmt_fn, void* user) {
    if (auto* s = state(bar)) {
        s->badge = badge;
        s->badge_fn = fmt_fn;
        s->badge_user = user;
        sync_badge(bar, *s);
    }
}

void ALG_CALL algui_scrollbar_set_badge_pinned(alg_widget bar, int32_t pinned) {
    if (auto* s = state(bar)) {
        s->badge_pinned = (pinned != 0);
        sync_badge(bar, *s);
    }
}

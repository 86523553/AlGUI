#include <algui/algui_navigation.h>
#include <algui/algui_layout.h>
#include <algui/algui_scroll.h>
#include "../extras_components.h"
#include "../shared/container_content.h"
#include "../shared/control_proc.h"
#include "../shared/widget_access.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace {
constexpr uint32_t kMagic = 0x50414745u;

struct PageHost {
    uint32_t magic = 0;
    std::map<alg_widget, alg_widget> focus;
    alg_widget active = 0, outgoing = 0;
    bool discard = false, reverse = false;
    int effect = 0;
    float duration = 0, elapsed = 0;
    alg_click_fn back = nullptr, shown = nullptr;
    void* back_user = nullptr;
    void* shown_user = nullptr;
    bool swipe = false, tracking = false;
    uint32_t finger = 0;
    float x = 0, y = 0;
};

PageHost* state_of(alg_widget host) {
    auto* s = static_cast<PageHost*>(algui_instance_data_of_class(host, ALGUI_CLASS_PAGE_HOST));
    return s && s->magic == kMagic && algui_attached_instance_data(host) == s ? s : nullptr;
}

// Child bounds are in window coordinates. A scroll view or a nested page host
// translates its own content on Resize, so move only its outer frame here.
void translate(alg_widget root, float dx, float dy) {
    for (int i = 0, n = alg_widget_child_count(root); i < n; ++i) {
        const auto child = alg_widget_child_at(root, i);
        auto r = alg_widget_get_bounds(child);
        r.x += dx;
        r.y += dy;
        alg_widget_set_bounds(child, &r);
        if (!algui_instance_data_of_class(child, ALGUI_CLASS_SCROLL_VIEW) &&
            !algui_instance_data_of_class(child, ALGUI_CLASS_PAGE_HOST)) translate(child, dx, dy);
    }
}

void fit(alg_widget host, alg_widget page) {
    const auto r = alg_widget_get_bounds(host);
    const auto old = alg_widget_get_bounds(page);
    if (old.x != r.x || old.y != r.y) translate(page, r.x - old.x, r.y - old.y);
    alg_widget_set_bounds(page, &r);
}

bool belongs(alg_widget page, alg_widget widget) {
    for (auto w = widget; w; w = alg_widget_parent(w))
        if (w == page) return true;
    return false;
}

void finish(PageHost& s) {
    const auto old = std::exchange(s.outgoing, 0);
    s.duration = 0;
    if (s.active) algui_present_layer(s.active, 0, 1);
    if (!old) return;
    alg_widget_set_visible(old, 0);
    algui_present_layer(old, 0, 1);
    if (std::exchange(s.discard, false)) {
        s.focus.erase(old);
        alg_widget_destroy(old);
    }
}

void present(alg_widget host, const PageHost& s) {
    if (!s.duration) return;
    const float t = alg_easing_eval(ALG_EASE_OUT_CUBIC, s.elapsed / s.duration);
    if (s.effect == ALGUI_PAGE_SLIDE) {
        const float distance = alg_widget_get_bounds(host).w * (s.reverse ? -1 : 1);
        algui_present_layer(s.active, distance * (1 - t), 1);
        algui_present_layer(s.outgoing, -distance * t, 1);
    } else {
        algui_present_layer(s.active, 0, t);
        algui_present_layer(s.outgoing, 0, 1 - t);
    }
}

void request_back(alg_widget host) {
    if (auto* s = state_of(host); s && s->back) s->back(host, s->back_user);
}

int32_t handle(alg_widget self, int32_t event, const alg_widget_event_info* info, PageHost* s) {
    switch (event) {
    case ALG_WE_INIT:
        alg_widget_set_clip_children(self, 1);
        return 1;
    case ALG_WE_RESIZE:
        if (alg_widget_style_number(self, ALGUI_STYLE_FILL_PARENT, 0, ALG_STYLE_ANY_STATE)) {
            const auto parent = alg_widget_get_bounds(alg_widget_parent(self));
            alg_widget_set_bounds(self, &parent);
        }
        for (const auto& [page, focus] : s->focus)
            if (alg_widget_parent(page) == self) fit(self, page);
        present(self, *s);
        return 1;
    case ALG_WE_TICK:
        if (!s->duration || !info) return 0;
        s->elapsed += std::max(0.f, info->delta);
        if (s->elapsed < s->duration) {
            present(self, *s);
            return 1;
        }
        finish(*s);
        alg_widget_invalidate(self);
        if (state_of(self) == s && s->shown) s->shown(self, s->shown_user);
        return 0;
    case ALG_WE_PAN_BEGIN:
        if (!info || !s->swipe || !s->back || info->x < 0 || info->x > 24) break;
        s->tracking = true;
        s->finger = info->pointer_id;
        s->x = info->x;
        s->y = info->y;
        break;
    case ALG_WE_PAN_CANCEL:
        s->tracking = false;
        break;
    case ALG_WE_PAN_END:
        if (info && s->tracking && s->finger == info->pointer_id) {
            s->tracking = false;
            const float dx = info->x - s->x;
            const float threshold = std::clamp(alg_widget_get_bounds(self).w * 0.18f, 48.f, 96.f);
            if (dx >= threshold && dx > 2 * std::abs(info->y - s->y)) {
                request_back(self);
                return 1;
            }
        }
        break;
    }
    return event == ALG_WE_CURSOR_QUERY ? -1 : 0;
}

int32_t ALG_CALL page_proc(alg_widget self, int32_t event, const alg_widget_event_info* info, void*) {
    return algui::extras::control_proc<PageHost, kMagic>(self, event, info, handle);
}
} // namespace

int32_t algui_page_host_register(alg_engine engine) {
    const alg_widget_class cls{sizeof(alg_widget_class), ALGUI_CLASS_PAGE_HOST, sizeof(PageHost),
                               ALG_WCF_INTERACTIVE, ALG_CURSOR_ARROW, page_proc, nullptr};
    return alg_widget_class_register(engine, &cls);
}

alg_widget ALG_CALL algui_page_host_add(alg_widget host) {
    auto* s = state_of(host);
    if (!s) return 0;
    const auto page = algui_add_layer(host);
    if (page) s->focus.emplace(page, 0);
    return page;
}

int ALG_CALL algui_page_host_show(alg_widget host, alg_widget page, int transition, int duration_ms, int back) {
    auto* s = state_of(host);
    if (!s || !page || !s->focus.contains(page) || alg_widget_parent(page) != host ||
        (s->discard && s->outgoing == page)) return 0;
    if (s->active == page) return 1;
    finish(*s);
    if (state_of(host) != s) return 0;
    const auto old = std::exchange(s->active, page);
    s->outgoing = old;
    s->tracking = false;
    const auto focus = alg_window_focused_widget(alg_widget_window(host));
    const bool leaving = old && belongs(old, focus);
    if (leaving) s->focus[old] = focus;
    if (old) alg_widget_set_enabled(old, 0);
    fit(host, page);
    alg_widget_set_enabled(page, 1);
    alg_widget_set_visible(page, 1);
    algui_mdi_raise_child(page);
    alg_widget_notify_resize(page);
    if (state_of(host) != s || s->active != page) return 0;
    s->reverse = back != 0;
    s->effect = transition;
    s->elapsed = 0;
    s->duration = old && (transition == ALGUI_PAGE_SLIDE || transition == ALGUI_PAGE_FADE)
        ? static_cast<float>(std::clamp(duration_ms, 0, 5000)) : 0.f;
    if (s->duration) {
        present(host, *s);
        alg_widget_request_frame(host, 0);
    } else finish(*s);
    if (state_of(host) != s || s->active != page) return 0;
    alg_widget_invalidate(host);
    if (leaving || focus == host) {
        const auto saved = s->focus[page];
        alg_widget_set_focus(saved && algui_restore_content_focus(page, saved) == saved ? saved : host);
    }
    if (state_of(host) == s && s->active == page && !s->duration && s->shown)
        s->shown(host, s->shown_user);
    return 1;
}

void ALG_CALL algui_page_host_remove(alg_widget host, alg_widget page) {
    auto* s = state_of(host);
    if (!s || !s->focus.contains(page)) return;
    if (s->outgoing == page) {
        s->discard = true;
        return;
    }
    if (s->active == page) {
        s->active = 0;
        finish(*s);
        if (state_of(host) != s) return;
    }
    s->focus.erase(page);
    alg_widget_invalidate(host);
    if (alg_widget_parent(page) == host) alg_widget_destroy(page);
}

void ALG_CALL algui_page_host_on_back(alg_widget host, int swipe_enabled, alg_click_fn callback, void* user) {
    if (auto* s = state_of(host)) {
        s->swipe = swipe_enabled != 0;
        s->tracking = false;
        s->back = callback;
        s->back_user = user;
        algui_observe_back(host, callback ? request_back : nullptr);
    }
}

void ALG_CALL algui_page_host_on_shown(alg_widget host, alg_click_fn callback, void* user) {
    if (auto* s = state_of(host)) {
        s->shown = callback;
        s->shown_user = user;
    }
}

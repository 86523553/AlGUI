#include <algui/algui_mdi.h>
#include <algui/algui_extras.h>
#include "../shared/container_content.h"
#include "../shared/widget_access.h"

#include <algorithm>
#include <cmath>
#include <new>

namespace {
constexpr float kTitleHeight = 32.0f;
constexpr float kEdge = 6.0f;
constexpr float kButtonWidth = 36.0f;
constexpr float kMinWidth = 180.0f;
constexpr float kMinHeight = 110.0f;
enum class Part { None, Title, Maximize, Close };
enum Edge { Left = 1, Top = 2, Right = 4, Bottom = 8 };

struct Workspace;
struct Child {
    Workspace* workspace = nullptr;
    alg_widget frame =  0;
    alg_widget content =  0;
    alg_widget native_host =  0;
    alg_widget last_focus =  0;
    alg_rect normal{};
    alg_rect drag_origin{};
    alg_point press{};
    Part pressed = Part::None;
    Part hot = Part::None;
    int resize_edges = 0;
    bool moving = false;
    bool closing = false;
};

Child* child_of(alg_widget frame) {
    return static_cast<Child*>(algui_instance_data_of_class(frame, ALGUI_CLASS_MDI_CHILD));
}

struct Workspace {
    alg_widget area =  0;
    alg_widget active =  0;
    alg_widget maximized =  0;

    alg_rect bounds() const { return alg_widget_get_bounds(area); }

    bool allow_overflow() const {
        return alg_widget_style_number(area, ALGUI_STYLE_MDI_ALLOW_OVERFLOW, 0.0f,
                                       ALG_STYLE_ANY_STATE) != 0.0f;
    }

    void sync_hosts() const {
        if (alg_window win = alg_widget_window(area)) {
            alg_window_sync_native_hosts(win);
        }
    }

    void layout(Child& child) const {
        const alg_rect work = bounds();
        alg_rect rect = work;
        if (child.frame != maximized) {
            rect = child.normal;
            if (allow_overflow()) {
                rect.w = std::max(rect.w, std::min(kMinWidth, work.w));
                rect.h = std::max(rect.h, std::min(kMinHeight, work.h));
                const float grab_w = std::min(64.0f, rect.w);
                const float min_x = -(rect.w - grab_w);
                const float max_x = std::max(min_x, work.w - grab_w);
                const float max_y = std::max(0.0f, work.h - kTitleHeight);
                rect.x = work.x + std::clamp(rect.x, min_x, max_x);
                rect.y = work.y + std::clamp(rect.y, 0.0f, max_y);
            } else {
                rect.w = std::clamp(rect.w, std::min(kMinWidth, work.w), work.w);
                rect.h = std::clamp(rect.h, std::min(kMinHeight, work.h), work.h);
                rect.x = work.x + std::clamp(rect.x, 0.f, work.w - rect.w);
                rect.y = work.y + std::clamp(rect.y, 0.f, work.h - rect.h);
            }
        }
        alg_widget_set_bounds(child.frame, &rect);
        const alg_rect body{rect.x + kEdge, rect.y + kTitleHeight,
                            std::max(0.f, rect.w - 2 * kEdge),
                            std::max(0.f, rect.h - kTitleHeight - kEdge)};
        const auto old = alg_widget_get_bounds(child.content);
        algui_translate_children(child.content, body.x - old.x, body.y - old.y);
        alg_widget_set_bounds(child.content, &body);
        if (child.native_host) {
            alg_widget_set_bounds(child.native_host, &body);
        } else if (alg_widget_child_count(child.content) == 1) {
            alg_widget_set_bounds(alg_widget_child_at(child.content, 0), &body);
        }
    }

    void arrange() const {
        for (int i = 0, n = alg_widget_child_count(area); i < n; ++i) {
            Child* child = child_of(alg_widget_child_at(area, i));
            if (child && child->content && !child->closing) {
                alg_widget_set_visible(child->frame, !maximized || maximized == child->frame);
                layout(*child);
            }
        }
        sync_hosts();
    }

    void activate(Child& child, bool restore_focus) {
        if (active != child.frame) {
            active = child.frame;
            algui_mdi_raise_child(child.frame);
            if (maximized && maximized != active) {
                maximized = active;
                arrange();
            } else {
                sync_hosts();
            }
            alg_widget_invalidate(area);
        }
        if (restore_focus) {
            alg_widget target = algui_restore_content_focus(child.content, child.last_focus);
            alg_widget_set_focus(target ? target : child.frame);
        }
    }

    void toggle_maximize(Child& child) {
        algui_mdi_set_maximized(child.frame, maximized != child.frame);
    }

    void remove(Child& child) {
        if (active != child.frame) return;
        const bool was_maximized = maximized == child.frame;
        active = maximized = 0;
        for (int i = alg_widget_child_count(area); i > 0; --i) {
            Child* next = child_of(alg_widget_child_at(area, i - 1));
            if (next && next != &child && !next->closing) {
                if (was_maximized) maximized = next->frame;
                arrange();
                activate(*next, true);
                break;
            }
        }
        alg_widget_invalidate(area);
    }
};

Workspace* workspace_of(alg_widget area) {
    return static_cast<Workspace*>(algui_instance_data_of_class(area, ALGUI_CLASS_MDI_WORKSPACE));
}

Part part_at(const alg_rect& frame, float x, float y) {
    if (x < 0 || y < 0 || x >= frame.w || y >= std::min(frame.h, kTitleHeight))
        return Part::None;
    const float inner_right = frame.w - 1.0f;
    if (x >= inner_right - kButtonWidth) return Part::Close;
    if (x >= inner_right - 2.0f * kButtonWidth) return Part::Maximize;
    return Part::Title;
}

int edges_at(const Child& child, const alg_rect& frame, float x, float y) {
    if (child.workspace->maximized == child.frame || x < 0 || y < 0 ||
        x >= frame.w || y >= frame.h) return 0;
    return (x < kEdge ? Left : x >= frame.w - kEdge ? Right : 0) |
           (y < kEdge ? Top : y >= frame.h - kEdge ? Bottom : 0);
}

void fill(alg_canvas* canvas, alg_rect rect, alg_color color) {
    alg_canvas_fill_rect(canvas, &rect, color);
}

alg_color mdi_color(const Child& child, const char* key, alg_color fallback) {
    const alg_color sentinel{1, 2, 3, 0};
    auto eq = [](alg_color a, alg_color b) {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    };
    const alg_color local = alg_widget_style_color(child.frame, key, sentinel, ALG_STYLE_ANY_STATE);
    if (!eq(local, sentinel)) return local;
    if (child.workspace && child.workspace->area) {
        const alg_color inherited = alg_widget_style_color(child.workspace->area, key, sentinel, ALG_STYLE_ANY_STATE);
        if (!eq(inherited, sentinel)) return inherited;
    }
    return fallback;
}

void paint_frame(const Child& child, alg_canvas* canvas, const alg_rect& frame) {
    const bool active = child.workspace->active == child.frame;
    const bool max = child.workspace->maximized == child.frame;
    const alg_color border = active
        ? mdi_color(child, ALGUI_STYLE_MDI_BORDER_ACTIVE, {47, 94, 171, 255})
        : mdi_color(child, ALGUI_STYLE_MDI_BORDER_INACTIVE, {145, 156, 174, 255});
    const alg_color frame_bg = mdi_color(child, ALGUI_STYLE_MDI_FRAME_BG, {231, 236, 243, 255});
    const alg_color title_bg = active
        ? mdi_color(child, ALGUI_STYLE_MDI_TITLE_ACTIVE, {210, 225, 248, 255})
        : mdi_color(child, ALGUI_STYLE_MDI_TITLE_INACTIVE, {224, 230, 239, 255});
    const alg_color ink_active = mdi_color(child, ALGUI_STYLE_MDI_TITLE_TEXT, {30, 40, 56, 255});
    const alg_color ink = active
        ? ink_active
        : mdi_color(child, ALGUI_STYLE_MDI_TITLE_TEXT_INACTIVE, ink_active);
    const alg_color btn_hover = mdi_color(child, ALGUI_STYLE_MDI_BUTTON_HOVER, {189, 210, 241, 255});
    const alg_color close_hover = mdi_color(child, ALGUI_STYLE_MDI_CLOSE_HOVER, {190, 43, 56, 255});

    fill(canvas, frame, border);
    fill(canvas, {frame.x + 1, frame.y + 1, std::max(0.0f, frame.w - 2),
                  std::max(0.0f, frame.h - 2)}, frame_bg);
    const float title_height = std::min(frame.h, kTitleHeight);
    const alg_rect title{frame.x + 1, frame.y + 1, std::max(0.0f, frame.w - 2),
                         std::max(0.0f, title_height - 1)};
    fill(canvas, title, title_bg);
    if (frame.w < 2 * kButtonWidth + 2 || title_height < 18) return;
    const float inner_right = title.x + title.w;
    const alg_rect text{frame.x + 12, title.y,
                        std::max(0.0f, inner_right - 2 * kButtonWidth - (frame.x + 12) - 4),
                        title.h};
    alg_canvas_draw_text(canvas, child.frame, alg_widget_get_text(child.frame), &text,
                         ink, ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);

    const float y = std::floor(title.y + title.h * 0.5f);
    for (Part part : {Part::Maximize, Part::Close}) {
        const bool close = part == Part::Close;
        const float left = inner_right - (close ? kButtonWidth : 2 * kButtonWidth);
        const float x = std::floor(left + kButtonWidth * 0.5f);
        const bool highlighted = child.pressed != Part::None
                                     ? (child.pressed == part && child.hot == part)
                                     : (child.hot == part);
        if (highlighted) {
            fill(canvas, {left, title.y, kButtonWidth, title.h},
                 close ? close_hover : btn_hover);
        }
        const alg_color glyph = close && highlighted ? alg_color{255, 255, 255, 255} : ink;
        if (close) {
            const alg_point a[] = {{x-5,y-4},{x-4,y-5},{x+5,y+4},{x+4,y+5}};
            const alg_point b[] = {{x-5,y+4},{x-4,y+5},{x+5,y-4},{x+4,y-5}};
            alg_canvas_fill_polygon(canvas, a, 4, glyph);
            alg_canvas_fill_polygon(canvas, b, 4, glyph);
        } else {
            if (max) {
                fill(canvas, {x-2, y-5, 8, 1}, glyph);
                fill(canvas, {x-2, y-4, 1, 2}, glyph);
                fill(canvas, {x+5, y-4, 1, 7}, glyph);
                fill(canvas, {x+3, y+2, 2, 1}, glyph);
            }
            const alg_rect mark = max ? alg_rect{x-4.5f,y-1.5f,7,7}
                                      : alg_rect{x-4.5f,y-4.5f,9,9};
            alg_canvas_stroke_rect(canvas, &mark, glyph, 1.0f);
        }
    }
}

void update_drag(Child& child, const alg_rect& frame, float x, float y) {
    Workspace& work = *child.workspace;
    const alg_rect area = work.bounds();
    const float dx = frame.x + x - child.press.x;
    const float dy = frame.y + y - child.press.y;
    const auto original = child.drag_origin;
    auto next = original;
    if (child.moving) {
        next.x += dx;
        next.y += dy;
    } else {
        const float right = original.x + original.w;
        const float bottom = original.y + original.h;
        const float min_w = std::min(kMinWidth, original.w);
        const float min_h = std::min(kMinHeight, original.h);
        if (child.resize_edges & Left) {
            next.x = std::clamp(original.x + dx, area.x, std::max(area.x, right - min_w));
            next.w = right - next.x;
        }
        if (child.resize_edges & Right)
            next.w = std::clamp(original.w + dx, min_w, std::max(min_w, area.x + area.w - original.x));
        if (child.resize_edges & Top) {
            next.y = std::clamp(original.y + dy, area.y, std::max(area.y, bottom - min_h));
            next.h = bottom - next.y;
        }
        if (child.resize_edges & Bottom)
            next.h = std::clamp(original.h + dy, min_h, std::max(min_h, area.y + area.h - original.y));
    }
    next.x -= area.x;
    next.y -= area.y;
    child.normal = next;
    work.layout(child);
    // Retain the clamped position so restoring never jumps to a point outside the work area.
    child.normal = alg_widget_get_bounds(child.frame);
    child.normal.x -= area.x;
    child.normal.y -= area.y;
    work.sync_hosts();
    alg_widget_invalidate(work.area);
}

void on_descendant(alg_widget frame, alg_widget target, bool focused) {
    auto* child = child_of(frame);
    if (!child || child->closing || !child->workspace) return;
    if (focused) child->last_focus = target;
    child->workspace->activate(*child, !focused && child->workspace->active != frame);
}

int32_t ALG_CALL frame_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                            void*) {
    auto* storage = static_cast<Child*>(alg_widget_user_data(self));
    if (!storage) return 0;
    if (event == ALG_WE_INIT) {
        auto* state = new (storage) Child{};
        state->workspace = workspace_of(alg_widget_parent(self));
        if (!state->workspace) return 0;
        state->frame = self;
        state->normal = alg_widget_get_bounds(self);
        const auto area = state->workspace->bounds();
        state->normal.x -= area.x;
        state->normal.y -= area.y;
        alg_rect rect{};
        state->content = alg_container_create(self, &rect);
        if (!state->content) return 0;
        alg_widget_set_clip_children(self, 1);
        alg_widget_set_clip_children(state->content, 1);
        alg_widget_set_text_ellipsis(self, 1);
        algui_observe_descendants(self, on_descendant);
        state->workspace->layout(*state);
        state->workspace->activate(*state, true);
        return 1;
    }
    Child& child = *storage;
    auto* workspace = child.workspace;
    if (event == ALG_WE_DESTROY) {
        if (workspace && !child.closing) workspace->remove(child);
        child.~Child();
        return 1;
    }
    if (!workspace || child.closing || !child.content) return 0;
    const alg_rect frame = alg_widget_get_bounds(self);
    const float x = info->x, y = info->y;
    const int edges = edges_at(child, frame, x, y);
    const Part part = edges ? Part::None : part_at(frame, x, y);
    switch (event) {
        case ALG_WE_PAINT:
            if (info->canvas) paint_frame(child, info->canvas, frame);
            return 1;
        case ALG_WE_CURSOR_QUERY:
            if (edges) {
                const bool horizontal = (edges & (Left | Right)) != 0;
                const bool vertical = (edges & (Top | Bottom)) != 0;
                return horizontal && vertical ? ALG_CURSOR_SIZE_ALL
                     : horizontal ? ALG_CURSOR_SIZE_WE : ALG_CURSOR_SIZE_NS;
            }
            return -1;
        case ALG_WE_POINTER_DOWN:
            workspace->activate(child, true);
            child.press = {frame.x + x, frame.y + y};
            child.drag_origin = frame;
            child.resize_edges = edges;
            child.pressed = part;
            child.hot = part;
            child.moving = part == Part::Title && workspace->maximized != child.frame;
            alg_widget_invalidate(self);
            return 1;
        case ALG_WE_POINTER_MOVE:
            if (child.moving || child.resize_edges) {
                update_drag(child, frame, x, y);
            } else if (child.hot != part) {
                child.hot = part;
                alg_widget_invalidate(self);
            }
            return 1;
        case ALG_WE_POINTER_LEAVE:
            child.hot = Part::None;
            alg_widget_invalidate(self);
            return 1;
        case ALG_WE_POINTER_UP: {
            const Part pressed = child.pressed;
            if (child.moving || child.resize_edges) update_drag(child, frame, x, y);
            child.moving = false;
            child.resize_edges = 0;
            child.pressed = Part::None;
            child.hot = part;
            if (pressed == part && part == Part::Close) algui_mdi_close(self);
            else if (pressed == part && part == Part::Maximize) {
                child.hot = Part::None;
                workspace->toggle_maximize(child);
            } else alg_widget_invalidate(self);
            return 1;
        }
        case ALG_WE_DOUBLE_CLICK:
            if (part == Part::Title) {
                child.moving = false;
                workspace->toggle_maximize(child);
            }
            return 1;
        default:
            return 0;
    }
}

int32_t ALG_CALL workspace_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                                void*) {
    auto* state = static_cast<Workspace*>(alg_widget_user_data(self));
    if (!state) return 0;
    if (event == ALG_WE_INIT) {
        new (state) Workspace{};
        state->area = self;
        alg_widget_set_clip_children(self, 1);
        return 1;
    }
    if (event == ALG_WE_DESTROY) {
        for (int i = 0; i < alg_widget_child_count(self); ++i)
            if (auto* child = child_of(alg_widget_child_at(self, i))) child->workspace = nullptr;
        state->~Workspace();
        return 1;
    }
    if (event == ALG_WE_RESIZE) {
        if (alg_widget_style_number(self, ALGUI_STYLE_FILL_PARENT, 0, ALG_STATE_NORMAL) != 0) {
            const auto parent = alg_widget_get_bounds(alg_widget_parent(self));
            const auto margin = alg_widget_style_number(self, ALGUI_STYLE_FILL_MARGIN, 0, ALG_STATE_NORMAL);
            const alg_rect rect{parent.x + margin, parent.y + margin,
                                std::max(0.f, parent.w - 2 * margin), std::max(0.f, parent.h - 2 * margin)};
            alg_widget_set_bounds(self, &rect);
        }
        state->arrange();
        return 1;
    }
    if (event != ALG_WE_PAINT || !info->canvas) return 0;
    if (alg_widget_style_number(self, ALGUI_STYLE_FILL_PARENT, 0, ALG_STATE_NORMAL) != 0) {
        const auto parent = alg_widget_get_bounds(alg_widget_parent(self));
        const auto margin = alg_widget_style_number(self, ALGUI_STYLE_FILL_MARGIN, 0, ALG_STATE_NORMAL);
        const alg_rect rect{parent.x + margin, parent.y + margin,
                            std::max(0.f, parent.w - 2 * margin), std::max(0.f, parent.h - 2 * margin)};
        alg_widget_set_bounds(self, &rect);
    }
    state->arrange();
    fill(info->canvas, state->bounds(),
         alg_widget_style_color(self, ALG_STYLE_BACKGROUND, {242, 245, 250, 255}, ALG_STATE_NORMAL));
    return 1;
}
} // namespace

alg_widget ALG_CALL algui_mdi_create(alg_widget parent, const alg_rect* rect) {
    return alg_widget_create_ex(parent, ALGUI_CLASS_MDI_WORKSPACE, rect);
}

alg_widget ALG_CALL algui_mdi_add_child(alg_widget area, const char* title, const alg_rect* rect) {
    auto* workspace = workspace_of(area);
    if (!workspace || !rect) return 0;
    auto initial = *rect;
    const auto bounds = workspace->bounds();
    initial.x += bounds.x;
    initial.y += bounds.y;
    auto frame = alg_widget_create_ex(area, ALGUI_CLASS_MDI_CHILD, &initial);
    if (frame && !algui_mdi_content(frame)) {
        alg_widget_destroy(frame);
        return 0;
    }
    if (frame) alg_widget_set_text(frame, title);
    return frame;
}

alg_widget ALG_CALL algui_mdi_content(alg_widget frame) {
    auto* child = child_of(frame);
    return child && !child->closing ? child->content : 0;
}

alg_widget ALG_CALL algui_mdi_active(alg_widget area) {
    auto* workspace = workspace_of(area);
    return workspace ? workspace->active : 0;
}

void ALG_CALL algui_mdi_activate(alg_widget frame) {
    auto* child = child_of(frame);
    if (child && !child->closing && child->workspace) child->workspace->activate(*child, true);
}

void ALG_CALL algui_mdi_set_maximized(alg_widget frame, int32_t maximized) {
    auto* child = child_of(frame);
    if (!child || child->closing || !child->workspace) return;
    auto& workspace = *child->workspace;
    if (!maximized && workspace.maximized != frame) return;
    workspace.activate(*child, true);
    workspace.maximized = maximized ? frame : 0;
    workspace.arrange();
    alg_widget_invalidate(workspace.area);
}

int32_t ALG_CALL algui_mdi_is_maximized(alg_widget frame) {
    auto* child = child_of(frame);
    return child && child->workspace && child->workspace->maximized == frame;
}

void ALG_CALL algui_mdi_close(alg_widget frame) {
    auto* child = child_of(frame);
    if (!child || child->closing || !child->workspace) return;
    Workspace* ws = child->workspace;
    child->closing = true;
    alg_widget_set_visible(frame, 0);
    ws->remove(*child);
    ws->sync_hosts();
    alg_widget_destroy(frame);
}

alg_widget ALG_CALL algui_mdi_deploy_native_client(alg_widget frame) {
    auto* child = child_of(frame);
    if (!child || child->closing || !child->content || !child->workspace) return 0;
    if (child->native_host != 0) return child->native_host;
    const alg_rect body = alg_widget_get_bounds(child->content);
    alg_widget host = alg_native_host_create(child->content, &body);
    if (host == 0) return 0;
    // 默认给出经典设计器画布中性灰底色（业务可随时通过 ALG_STYLE_BACKGROUND 覆盖）
    alg_widget_set_bg_color(host, alg_color{160, 160, 160, 255});
    child->native_host = host;
    child->workspace->layout(*child);
    child->workspace->sync_hosts();
    alg_widget_invalidate(child->workspace->area);
    return host;
}

alg_widget ALG_CALL algui_mdi_native_host(alg_widget frame) {
    auto* child = child_of(frame);
    return (child && !child->closing) ? child->native_host : 0;
}

alg_native_handle ALG_CALL algui_mdi_native_client_handle(alg_widget frame) {
    alg_widget host = algui_mdi_native_host(frame);
    return host != 0 ? alg_native_host_handle(host) : alg_native_handle{};
}

int32_t algui_mdi_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_MDI_WORKSPACE;
    cls.proc = workspace_proc;
    cls.user_data_size = sizeof(Workspace);
    int registered = alg_widget_class_register(engine, &cls);
    cls.class_name_utf8 = ALGUI_CLASS_MDI_CHILD;
    cls.proc = frame_proc;
    cls.flags = ALG_WCF_INTERACTIVE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.user_data_size = sizeof(Child);
    return registered + alg_widget_class_register(engine, &cls);
}

#include "scene_content.hpp"
#include "../micro_demo/gallery.hpp"

#include <new>

namespace {
constexpr int per_group = 30;
constexpr const char* groups[] = {"开关", "导航", "路径", "滤镜", "3D", "反馈"};
constexpr int group_count = sizeof(groups) / sizeof(groups[0]);
constexpr float footer = 52, row_gap = 12;
constexpr const char* tile_class = "mobile.motion.tile";
using micro::Card;
using micro::rgba;

struct Motion final : alg_mobile_scene {
    bool populate() override;
    void layout(float w, float h) override;
    void refresh();
    void choose(int index);
    std::vector<Card> cards;
    micro::Theme theme = micro::make_theme(1);
    alg_widget title{}, count{}, play{}, night{}, scroll{};
    alg_widget tabs[group_count]{};
    alg_widget tiles[per_group]{};
    int group{};
    bool playing = true;
    float seconds[per_group * group_count]{};
};

void place(alg_widget w, float x, float y, float width, float height) {
    const alg_rect r{x, y, width, height};
    alg_widget_set_bounds(w, &r);
}

void highlight(Card& c, bool active) {
    if (!active && !c.hovered) return;
    c.hovered = active;
    alg_spring_set_target(&c.hover_lift, active ? 1.f : 0.f);
    if (c.on_hover) c.on_hover(c, active, c.mx, c.my);
}

alg_rect stage_for(const alg_rect& r) {
    const float width = std::min(224.f, r.w - 16);
    return {r.x + (r.w - width) / 2, r.y + 8, width, r.h - footer - 12};
}

void paint_tile(alg_canvas* cv, alg_widget self, const alg_rect& r,
                const Motion& app, const Card& c) {
    const auto& th = app.theme;
    const float lift = micro::clampf(c.hover_lift.value, 0, 1);
    alg_canvas_fill_round_rect(cv, &r, 16, micro::lerp_color(th.card_bg, th.card_hover_bg, lift));
    alg_canvas_stroke_round_rect(cv, &r, 16, micro::lerp_color(th.card_border, th.card_hover_border, lift), 1);

    const auto stage = stage_for(r);
    const alg_rect clip{r.x + 1, r.y + 1, r.w - 2, r.h - footer - 1};
    alg_canvas_push_clip_round_rect(cv, &r, 16);
    alg_canvas_push_clip_rect(cv, &clip);
    c.on_paint(cv, self, c, stage, th, app.seconds[c.id]);
    alg_canvas_pop_clip(cv);

    const float y = r.y + r.h - footer;
    const alg_rect line{r.x + 12, y, r.w - 24, 1};
    const alg_rect name{r.x + 13, y + 5, r.w - 65, 21};
    const alg_rect number{r.x + r.w - 52, y + 6, 39, 19};
    const alg_rect hint{r.x + 13, y + 25, r.w - 26, 20};
    char id[12];
    std::snprintf(id, sizeof id, "#%03d", c.id);
    alg_canvas_fill_rect(cv, &line, th.card_border);
    alg_canvas_draw_text_sized(cv, self, c.zh, &name, th.text, ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 14);
    alg_canvas_draw_text_sized(cv, self, id, &number, th.subtext, ALG_ALIGN_RIGHT, ALG_VALIGN_MIDDLE, 11);
    alg_canvas_draw_text_sized(cv, self, c.en, &hint, th.subtext, ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 11);
    alg_canvas_pop_clip(cv);
}

int32_t ALG_CALL tile_proc(alg_widget self, int32_t event, const alg_widget_event_info* info, void* user) {
    if (!info || event == ALG_WE_INIT || event == ALG_WE_DESTROY) return 0;
    auto& app = *static_cast<Motion*>(user);
    const auto slot = *static_cast<int*>(alg_widget_user_data(self));
    auto& c = app.cards[app.group * per_group + slot];
    const alg_rect r = alg_widget_get_bounds(self);
    if (event == ALG_WE_TICK || event == ALG_WE_PAINT) {
        const auto view = alg_widget_get_bounds(app.scroll);
        if (r.y + r.h <= view.y || r.y >= view.y + view.h || r.w <= 16) return 0;
        if (event == ALG_WE_PAINT) {
            paint_tile(info->canvas, self, r, app, c);
            return 1;
        }
        if (!app.playing) return 0;
        const float dt = micro::clampf(info->delta, 1, 50);
        app.seconds[c.id] += dt * .001f;
        micro::advance(c, dt, app.seconds[c.id]);
        return 1;
    }

    // The pointer router synthesizes a click only for a completed tap. Leave
    // vertical pans unconsumed so the parent scroll view owns inertia.
    const auto stage = stage_for(r);
    switch (event) {
        case ALG_WE_CONTACT_DOWN:
        case ALG_WE_CONTACT_MOVE:
        case ALG_WE_POINTER_MOVE:
        case ALG_WE_POINTER_DOWN:
            c.mx = c.normalized_x(info->x + r.x, stage);
            c.my = c.normalized_y(info->y + r.y, stage);
            if (event == ALG_WE_CONTACT_DOWN || event == ALG_WE_POINTER_DOWN) {
                c.pressed = true;
                c.dragging = false;
            }
            if (event == ALG_WE_POINTER_MOVE && c.pressed && c.on_drag) c.on_drag(c, c.mx);
            if (event == ALG_WE_CONTACT_DOWN || c.pressed || info->device == ALG_POINTER_MOUSE)
                highlight(c, true);
            if (event == ALG_WE_POINTER_DOWN && c.on_click) c.on_click(c, c.mx, c.my);
            break;
        case ALG_WE_PAN_UPDATE:
            // Lock the axis after the first pan so a shaky thumb neither
            // scrolls during a drag nor moves the slider while scrolling.
            if (c.pressed && (c.dragging || std::abs(info->dx) > std::abs(info->dy))) {
                c.dragging = true;
                if (c.on_drag) {
                    c.on_drag(c, c.mx);
                    alg_widget_invalidate(self);
                }
                return 1;
            }
            c.pressed = false;
            highlight(c, false);
            return 0;
        case ALG_WE_CONTACT_UP:
        case ALG_WE_CONTACT_CANCEL:
        case ALG_WE_POINTER_UP:
        case ALG_WE_POINTER_LEAVE:
            c.dragging = false;
            c.pressed = false;
            highlight(c, false);
            break;
        default:
            return 0;
    }
    alg_widget_invalidate(self);
    return 0;
}

void Motion::refresh() {
    alg_window_set_background_color(window, theme.bg);
    alg_widget_set_text_color(title, theme.text);
    alg_widget_set_text_color(count, theme.subtext);
    alg_widget_set_text(play, playing ? "暂停" : "播放");
    alg_widget_set_style_color_all(play, ALG_STYLE_BACKGROUND, theme.surface);
    alg_widget_set_style_color_all(play, ALG_STYLE_TEXT_COLOR, theme.text);
    alg_widget_set_style_color_all(scroll, ALG_STYLE_BACKGROUND, theme.bg);
    for (int i = 0; i < group_count; ++i) {
        alg_widget_set_style_color_all(tabs[i], ALG_STYLE_BACKGROUND, i == group ? theme.accent : theme.bg);
        alg_widget_set_style_color_all(tabs[i], ALG_STYLE_TEXT_COLOR, i == group ? rgba(255,255,255) : theme.subtext);
    }
    alg_widget_invalidate(scroll);
    if (playing) alg_widget_request_frame(scroll, 1);
}

void Motion::choose(int index) {
    for (int i = 0; i < per_group; ++i) {
        auto& card = cards[group * per_group + i];
        card.pressed = false;
        card.dragging = false;
        highlight(card, false);
    }
    group = index;
    algui_scroll_view_set_offset(scroll, 0);
    refresh();
}

void ALG_CALL pressed(alg_widget sender, void* data) {
    auto& app = *static_cast<Motion*>(data);
    if (sender == app.night) app.theme = micro::make_theme(algui_switch_is_on(sender) ? 1.f : 0.f);
    else if (sender == app.play) app.playing = !app.playing;
    else {
        for (int i = 0; i < group_count; ++i)
            if (sender == app.tabs[i]) return app.choose(i);
    }
    app.refresh();
}

bool Motion::populate() {
    micro::init_cards(cards);
    if (cards.size() != per_group * group_count) return false;
    for (int i = 0; i < int(cards.size()); ++i)
        if (cards[i].id != i || cards[i].set_id != i / per_group + 1 || !cards[i].on_paint) return false;
    alg_widget_class cls{};
    cls.struct_size = sizeof cls;
    cls.class_name_utf8 = tile_class;
    cls.user_data_size = sizeof(int);
    cls.flags = ALG_WCF_INTERACTIVE;
    cls.proc = tile_proc;
    cls.user = this;
    if (!alg_widget_class_register(engine, &cls)) return false;

    const auto root = alg_window_root(window);
    const alg_rect initial{};
    auto button = [&](const char* text) {
        auto w = alg_button_create(root, &initial, text);
        alg_widget_set_font_size(w, 14);
        alg_widget_set_style_number(w, ALG_STYLE_BORDER_RADIUS, 18, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(w, ALG_STYLE_PADDING_X, 0, ALG_STYLE_ANY_STATE);
        alg_widget_on_click(w, pressed, this);
        return w;
    };
    title = alg_label_create(root, &initial, "动效画廊");
    alg_widget_set_font_size(title, 23);
    alg_widget_set_font_weight(title, 700);
    count = alg_label_create(root, &initial, "180 项");
    alg_widget_set_font_size(count, 13);
    play = button("暂停");
    night = alg_widget_create_ex(root, ALGUI_CLASS_SWITCH, &initial);
    algui_switch_set_variant(night, ALGUI_SWITCH_DAY_NIGHT);
    algui_switch_snap_on(night, 1);
    alg_widget_on_click(night, pressed, this);
    for (int i = 0; i < group_count; ++i)
        if (!(tabs[i] = button(groups[i]))) return false;

    scroll = alg_widget_create_ex(root, ALGUI_CLASS_SCROLL_VIEW, &initial);
    if (!scroll || !night || !title || !count || !play) return false;
    alg_widget_set_style_number(scroll, ALG_STYLE_BORDER_WIDTH, 0, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(scroll, ALGUI_STYLE_SCROLLBAR_WIDTH, 3, ALG_STYLE_ANY_STATE);
    for (int i = 0; i < per_group; ++i) {
        tiles[i] = alg_widget_create_ex(scroll, tile_class, &initial);
        if (!tiles[i]) return false;
        *static_cast<int*>(alg_widget_user_data(tiles[i])) = i;
    }
    refresh();
    return true;
}

void Motion::layout(float w, float h) {
    constexpr float pad = 14;
    const float top = h < 430 ? 50 : 64;
    const float list = top + 52;
    const float span = std::max(1.f, w - pad * 2);
    place(title, pad, 0, 100, top);
    place(count, pad + 104, 2, 62, top);
    alg_widget_set_visible(count, w >= 340);
    place(play, w - pad - 132, (top - 36) / 2, 60, 36);
    place(night, w - pad - 60, (top - 28) / 2, 60, 28);
    const float tab_w = span / group_count;
    for (int i = 0; i < group_count; ++i)
        place(tabs[i], pad + i * tab_w, top, tab_w - 2, 38);
    place(scroll, 0, list, w, std::max(1.f, h - list));
    algui_scroll_view_set_offset(scroll, 0);
    const int columns = std::clamp(int((span + row_gap) / 207), 1, 5);
    const float step = (span + row_gap) / columns;
    const float tile_h = 188;
    for (int i = 0; i < per_group; ++i)
        place(tiles[i], pad + i % columns * step, list + 4 + i / columns * (tile_h + row_gap),
              step - row_gap, tile_h);
}

} // namespace

alg_mobile_scene* make_content() { return new (std::nothrow) Motion; }

#include "scene_content.hpp"
#include <algui/algui_buttons.h>
#include <algui/algui_scroll.h>

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <new>

namespace {
struct Swatch { const char* name; unsigned rgb; };
constexpr Swatch palette[]{
    {"松石", 0x11776D}, {"湖蓝", 0x226BA7}, {"桔梗", 0x6251A5}, {"胭脂", 0xA33960},
    {"朱果", 0xBA4A37}, {"琥珀", 0x945E1C}, {"苔绿", 0x547238}, {"墨青", 0x214B55},
    {"靛蓝", 0x39498A}, {"葡萄", 0x72426F}, {"赤陶", 0x974D3F}, {"檀木", 0x734735},
    {"竹青", 0x2E7152}, {"群青", 0x244DAD}, {"烟紫", 0x735C89}, {"梅红", 0xB62E53},
    {"赭石", 0x96592C}, {"石墨", 0x36414A},
};
constexpr int count = static_cast<int>(std::size(palette));
constexpr alg_color color(unsigned rgb) {
    return {uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb), 255};
}
constexpr auto paper = color(0xF8F9F7);
constexpr auto ink = color(0x192D31);
constexpr auto muted = color(0x637579);
constexpr auto white = color(0xFFFFFF);
struct Row { alg_widget chip, name, code; };

void place(alg_widget w, float x, float y, float width, float height) {
    const alg_rect rect{x, y, width, height};
    alg_widget_set_bounds(w, &rect);
}
void round_edges(alg_widget w, float radius) {
    alg_widget_set_style_number(w, ALG_STYLE_BORDER_RADIUS, radius, ALG_STYLE_ANY_STATE);
}
alg_widget label(alg_widget parent, const char* title, float size, int weight, alg_color fg,
                 alg_halign align = ALG_ALIGN_LEFT) {
    const alg_rect rect{};
    auto w = alg_label_create(parent, &rect, title);
    alg_widget_set_font_size(w, size);
    alg_widget_set_font_weight(w, weight);
    alg_widget_set_text_color(w, fg);
    alg_widget_set_text_align(w, align, ALG_VALIGN_MIDDLE);
    return w;
}
} // namespace

struct Palette final : alg_mobile_scene {
    bool populate() override;
    void layout(float width, float height) override;
    int selected{};
    alg_widget title{}, brand{}, preview{}, name{}, hex{}, next{}, heading{}, total{}, scroll{};
    Row rows[count]{};
};

namespace {
void select_color(Palette& s, int index) {
    s.selected = index;
    const auto& swatch = palette[index];
    char hex[8];
    std::snprintf(hex, sizeof hex, "#%06X", swatch.rgb);
    alg_widget_set_style_color_all(s.preview, ALG_STYLE_BACKGROUND, color(swatch.rgb));
    alg_widget_set_text(s.name, swatch.name);
    alg_widget_set_text(s.hex, hex);
    alg_widget_set_style_color_all(s.next, ALG_STYLE_TEXT_COLOR, color(swatch.rgb));
    for (int i = 0; i < count; ++i)
        alg_widget_set_text(s.rows[i].chip, i == index ? "✓" : "");
}

void ALG_CALL choose(alg_widget sender, void* data) {
    auto& s = *static_cast<Palette*>(data);
    if (sender == s.next) return select_color(s, (s.selected + 1) % count);
    for (int i = 0; i < count; ++i) {
        auto& row = s.rows[i];
        if (sender == row.chip || sender == row.name || sender == row.code)
            return select_color(s, i);
    }
}

alg_widget button(Palette& s, alg_widget parent, const char* title,
                  alg_color bg, alg_color fg, float size, alg_halign align) {
    const alg_rect rect{};
    auto w = alg_button_create(parent, &rect, title);
    alg_widget_set_style_color_all(w, ALG_STYLE_BACKGROUND, bg);
    alg_widget_set_style_color_all(w, ALG_STYLE_TEXT_COLOR, fg);
    alg_widget_set_style_number(w, ALG_STYLE_PADDING_X, 0, ALG_STYLE_ANY_STATE);
    alg_widget_set_font_size(w, size);
    alg_widget_set_text_align(w, align, ALG_VALIGN_MIDDLE);
    alg_widget_on_click(w, choose, &s);
    return w;
}

} // namespace

bool Palette::populate() {
    auto& s = *this;
    const alg_rect rect{};
    const auto root = alg_window_root(s.window);
    alg_window_set_background_color(s.window, paper);
    s.title = label(root, "色彩手册", 26, 700, ink);
    s.brand = label(root, "AlGUI", 19, 700, muted, ALG_ALIGN_RIGHT);
    s.preview = alg_widget_create_ex(root, ALGUI_CLASS_GROUP_BOX, &rect);
    alg_widget_set_style_number(s.preview, ALG_STYLE_BORDER_WIDTH, 0, ALG_STYLE_ANY_STATE);
    round_edges(s.preview, 20);
    s.name = label(s.preview, "", 32, 700, white);
    s.hex = label(s.preview, "", 16, 500, white);
    s.next = button(s, s.preview, "换一色", white, ink, 16, ALG_ALIGN_CENTER);
    round_edges(s.next, 24);
    s.heading = label(root, "全部颜色", 18, 600, ink);
    char total[24];
    std::snprintf(total, sizeof total, "%d 色", count);
    s.total = label(root, total, 14, 500, muted, ALG_ALIGN_RIGHT);
    s.scroll = alg_widget_create_ex(root, ALGUI_CLASS_SCROLL_VIEW, &rect);
    if (!s.title || !s.brand || !s.preview || !s.name || !s.hex || !s.next ||
        !s.heading || !s.total || !s.scroll) return false;
    alg_widget_set_style_color_all(s.scroll, ALG_STYLE_BACKGROUND, paper);
    alg_widget_set_style_number(s.scroll, ALG_STYLE_BORDER_WIDTH, 0, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(s.scroll, ALGUI_STYLE_SCROLLBAR_WIDTH, 4, ALG_STYLE_ANY_STATE);
    for (int i = 0; i < count; ++i) {
        auto& row = s.rows[i];
        char hex[8];
        std::snprintf(hex, sizeof hex, "#%06X", palette[i].rgb);
        row.chip = button(s, s.scroll, "", color(palette[i].rgb), white, 20, ALG_ALIGN_CENTER);
        round_edges(row.chip, 13);
        row.name = button(s, s.scroll, palette[i].name, paper, ink, 17, ALG_ALIGN_LEFT);
        row.code = button(s, s.scroll, hex, paper, muted, 15, ALG_ALIGN_RIGHT);
        if (!row.chip || !row.name || !row.code) return false;
    }
    select_color(s, 0);
    return true;
}

void Palette::layout(float width, float h) {
    const float w = std::min(600.f, width);
    const float x = (width - w) / 2 + 20;
    const float span = std::max(1.f, w - 40);
    const bool compact = h < 500;
    const float top = compact ? 50 : 74;
    const float hero = compact ? 96 : 146;
    const float list = top + hero + (compact ? 44 : 64);
    place(title, x, 0, span - 64, top);
    place(brand, x + span - 64, 0, 64, top);
    place(preview, x, top, span, hero);
    place(name, x + 22, top + hero / 2 - 38, span - 132, 48);
    place(hex, x + 22, top + hero / 2 + 12, span - 132, 26);
    place(next, x + span - 112, top + hero / 2 - 24, 92, 48);
    place(heading, x, top + hero, span - 64, list - top - hero);
    place(total, x + span - 64, top + hero, 64, list - top - hero);
    place(scroll, x, list, span + 12, std::max(1.f, h - list));
    // Settle the viewport origin before placing children in window coordinates.
    algui_scroll_view_set_offset(scroll, 0);
    for (int i = 0; i < count; ++i) {
        const float y = list + i * 64;
        place(rows[i].chip, x, y + 6, 48, 48);
        place(rows[i].name, x + 60, y, span - 148, 60);
        place(rows[i].code, x + span - 88, y, 88, 60);
    }
}

alg_mobile_scene* make_content() { return new (std::nothrow) Palette; }

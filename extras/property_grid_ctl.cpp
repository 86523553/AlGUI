#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"
#include "shared/popup_layer.h"
#include "shared/surface_color.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kPropGridMagic   = 0x50524744u; // 'PRGD'
constexpr uint32_t kColorPopupMagic = 0x50434C50u; // 'PCLP'
constexpr const char* kColorPopupClass = "algui.property_grid.color_popup";

// 默认调色板。
constexpr alg_color kClassicBg          {208, 222, 227, 255}; // #D0DEE3 palette[50]
constexpr alg_color kClassicCellBg      {255, 255, 255, 255}; // #FFFFFF palette[52]
constexpr alg_color kClassicLine        {158, 162, 180, 255}; // #9EA2B4 palette[48]
constexpr alg_color kClassicText        {  0,   0, 128, 255}; // #000080 palette[49]
constexpr alg_color kClassicValue       {  0,   0,   0, 255}; // #000000 palette[51]
constexpr alg_color kClassicSelBg       {  0,  96, 192, 255}; // #0060C0 palette[54]
constexpr alg_color kClassicSelText     {255, 255, 255, 255}; // #FFFFFF palette[53]
constexpr alg_color kClassicDisabled    { 96,  96,  96, 255}; // #606060 disabledSub
constexpr alg_color kClassicScrollBg    {240, 240, 240, 255}; // #F0F0F0
constexpr alg_color kClassicScrollThumb {120, 120, 120, 255}; // #787878
constexpr alg_color kClassicBtnBg       {192, 192, 192, 255}; // #C0C0C0
constexpr alg_color kClassicBtnFg       {  0,   0,   0, 255}; // #000000
constexpr alg_color kModernAccentDef    {156, 114, 255, 255}; // #9C72FF

constexpr float kScrollBarW  = 16.0f;
constexpr float kGutterW     = 16.0f;
constexpr float kSwatchW     = 30.0f;
constexpr int32_t kPageRows  = 8;

struct ClassicColorEntry {
    uint32_t    rgb;   // 0x00RRGGBB
    const char* name;
};

constexpr ClassicColorEntry kClassicColors[32] = {
    {0x000000u, "黑色"}, {0x000080u, "藏青"}, {0x008000u, "墨绿"}, {0x008080u, "深青"},
    {0x800000u, "红褐"}, {0x800080u, "紫红"}, {0x808000u, "褐绿"}, {0xC0C0C0u, "浅灰"},
    {0x808080u, "灰色"}, {0x0000FFu, "蓝色"}, {0x00FF00u, "绿色"}, {0x00FFFFu, "艳青"},
    {0xFF0000u, "红色"}, {0xFF00FFu, "品红"}, {0xFFFF00u, "黄色"}, {0xFFFFFFu, "白色"},
    {0x8080FFu, "蓝灰"}, {0x5830E0u, "藏蓝"}, {0x80E000u, "嫩绿"}, {0x00E080u, "青绿"},
    {0xC06000u, "黄褐"}, {0xFFA8FFu, "粉红"}, {0xD8D800u, "嫩黄"}, {0xECECECu, "银白"},
    {0x9000FFu, "紫色"}, {0x0088FFu, "天蓝"}, {0x80A080u, "灰绿"}, {0x0060C0u, "青蓝"},
    {0xFF8000u, "橙黄"}, {0xFF5080u, "桃红"}, {0xFF80C0u, "芙红"}, {0x606060u, "深灰"},
};

constexpr const char* kColorOther       = "其它颜色";
constexpr const char* kColorOtherDots   = "其它颜色...";
constexpr const char* kColorUnset       = "未设定";
constexpr const char* kColorDefault     = "默认底色";
constexpr const char* kColorTransparent = "透明色";

alg_color style_color(alg_widget w, const char* name, alg_color fallback) {
    return alg_widget_style_color(w, name, fallback, ALG_STYLE_ANY_STATE);
}

alg_color rgb_to_alg_color(uint32_t rgb) {
    return alg_color{
        static_cast<uint8_t>((rgb >> 16) & 0xFFu),
        static_cast<uint8_t>((rgb >> 8) & 0xFFu),
        static_cast<uint8_t>(rgb & 0xFFu),
        255
    };
}

float swatch_luma(alg_color c) {
    return 0.299f * static_cast<float>(c.r)
         + 0.587f * static_cast<float>(c.g)
         + 0.114f * static_cast<float>(c.b);
}

alg_color color_with_alpha(alg_color c, float a01) {
    const float k = clamp_float(a01, 0.0f, 1.0f);
    return alg_color{c.r, c.g, c.b, static_cast<uint8_t>(k * 255.0f + 0.5f)};
}

alg_color swatch_center_dot_color(alg_color sw) {
    return swatch_luma(sw) >= 172.0f
        ? alg_color{24, 26, 36, 238}
        : alg_color{255, 255, 255, 248};
}

alg_color swatch_ring_color(alg_color sw, alg_color accent, bool dark_bg) {
    const float lum = swatch_luma(sw);
    if (dark_bg && lum < 54.0f) {
        return blend_color(sw, accent, lum < 18.0f ? 0.90f : 0.62f);
    }
    if (!dark_bg && lum > 218.0f) {
        return blend_color(sw, accent, lum > 238.0f ? 0.85f : 0.55f);
    }
    return sw;
}

alg_color swatch_pill_tint_color(alg_color sw, alg_color muted, bool dark_bg) {
    const float lum = swatch_luma(sw);
    if (dark_bg && lum < 40.0f) {
        return blend_color(sw, muted, 0.55f);
    }
    if (!dark_bg && lum > 228.0f) {
        return blend_color(sw, muted, 0.45f);
    }
    return sw;
}

alg_color swatch_pill_text_color(alg_color sw, bool dark_bg) {
    const float lum = swatch_luma(sw);
    if (dark_bg) {
        if (lum >= 136.0f) return sw;
        const float need = clamp_float((148.0f - lum) / std::max(1.0f, 246.0f - lum), 0.0f, 0.82f);
        return blend_color(sw, alg_color{244, 246, 255, 255}, need);
    }
    if (lum <= 118.0f) return sw;
    const float need = clamp_float((lum - 106.0f) / std::max(1.0f, lum - 28.0f), 0.0f, 0.80f);
    return blend_color(sw, alg_color{26, 30, 42, 255}, need);
}

void draw_swatch_contrast_rim(alg_canvas* canvas, const alg_rect& r, float radius,
                              alg_color sw, bool dark_bg) {
    const float lum = swatch_luma(sw);
    const alg_color rim = dark_bg
        ? alg_color{255, 255, 255, static_cast<uint8_t>(lum < 50.0f ? 78 : 34)}
        : alg_color{0, 0, 0, static_cast<uint8_t>(lum > 210.0f ? 62 : 30)};
    alg_canvas_stroke_round_rect(canvas, &r, radius, rim, 1.0f);
}

const char* classic_color_name(uint32_t color_argb, bool transparent_default) {
    if (color_argb == ALGUI_PROP_COLOR_DEFAULT) {
        return transparent_default ? kColorTransparent : kColorDefault;
    }
    if (color_argb == ALGUI_PROP_COLOR_UNSET) {
        return kColorUnset;
    }
    const uint32_t rgb = color_argb & 0x00FFFFFFu;
    for (const auto& entry : kClassicColors) {
        if (entry.rgb == rgb) return entry.name;
    }
    return kColorOther;
}

int32_t prop_button_kind(int32_t kind) {
    switch (kind) {
        case ALGUI_PROP_BOOL:
        case ALGUI_PROP_ENUM:
        case ALGUI_PROP_COLOR:
            return 1; // 下拉箭头
        case ALGUI_PROP_ELLIPSIS:
        case ALGUI_PROP_TEXT_ELLIPSIS:
            return 2; // 省略号 ...
        default:
            return 0;
    }
}

bool prop_is_inline_editable(int32_t kind) {
    return kind == ALGUI_PROP_TEXT || kind == ALGUI_PROP_INT || kind == ALGUI_PROP_TEXT_ELLIPSIS;
}

struct PropRow {
    std::string name;
    std::string value;
    std::vector<std::string> options;
    std::string description;
    int32_t     kind       = ALGUI_PROP_TEXT;
    uint32_t    flags      = 0u;
    uint32_t    color_argb = 0u;
    int32_t     indent     = 0;
    void*       user_data  = nullptr;
};

struct PropGridState {
    uint32_t magic = 0;
    std::vector<PropRow> rows;
    std::string empty_text = "无对应的窗口";

    int32_t selected   = -1; // 逻辑行下标（rows 下标）
    int32_t hover_row  = -1; // 悬停行下标
    int32_t scroll_row = 0;  // 视觉可见行下标（visible 列表下标）
    float   auto_name_w = 88.0f;
    bool    name_w_dirty = true;

    // 滚动条交互状态
    bool    sb_hover    = false;
    bool    sb_dragging = false;
    float   sb_drag_start_y = 0.0f;
    int32_t sb_drag_start_row = 0;

    // 复用单个行内 edit_box
    alg_widget edit =  0;
    int32_t     edit_row = -1;
    int32_t     edit_entering = 0;
    std::string edit_original;

    // 活动弹层
    alg_widget popup_panel =  0;
    alg_widget popup_child =  0;
    int32_t     popup_row   = -1;
    int32_t     popup_kind  = 0;

    // 回调
    algui_prop_grid_select_fn       on_select = nullptr;
    void*                           select_user = nullptr;
    algui_prop_grid_change_fn       on_change = nullptr;
    void*                           change_user = nullptr;
    algui_prop_grid_action_fn       on_action = nullptr;
    void*                           action_user = nullptr;
    algui_prop_grid_context_menu_fn on_context_menu = nullptr;
    void*                           context_menu_user = nullptr;
    bool                            opening_context_menu = false;
};

PropGridState* prop_of(alg_widget w) {
    return static_cast<PropGridState*>(state_of(w, kPropGridMagic));
}

std::vector<std::string> split_options(const char* s) {
    std::vector<std::string> out;
    if (s == nullptr || s[0] == '\0') return out;
    const char* p = s;
    while (*p != '\0') {
        const char* sep = std::strchr(p, '\n');
        if (sep == nullptr) {
            out.emplace_back(p);
            break;
        }
        out.emplace_back(p, static_cast<size_t>(sep - p));
        p = sep + 1;
    }
    return out;
}

bool prop_has_categories(const PropGridState& s) {
    for (const PropRow& r : s.rows) {
        if (r.kind == ALGUI_PROP_CATEGORY) return true;
    }
    return false;
}

std::vector<int32_t> prop_visible_rows(const PropGridState& s) {
    std::vector<int32_t> out;
    out.reserve(s.rows.size());
    bool collapsed = false;
    for (int32_t i = 0; i < static_cast<int32_t>(s.rows.size()); ++i) {
        const PropRow& r = s.rows[static_cast<size_t>(i)];
        if (r.kind == ALGUI_PROP_CATEGORY) {
            out.push_back(i);
            collapsed = (r.flags & ALGUI_PROP_FLAG_COLLAPSED) != 0u;
        } else if (!collapsed) {
            out.push_back(i);
        }
    }
    return out;
}

int32_t prop_find_visible_pos(const std::vector<int32_t>& vis, int32_t logical_row) {
    for (int32_t i = 0; i < static_cast<int32_t>(vis.size()); ++i) {
        if (vis[static_cast<size_t>(i)] == logical_row) return i;
    }
    return -1;
}

void prop_close_popup(PropGridState& s) {
    if (s.popup_panel != 0 && popup_state(s.popup_panel) != 0) {
        algui_popup_close(s.popup_panel);
    }
    s.popup_panel = 0;
    s.popup_child = 0;
    s.popup_row   = -1;
    s.popup_kind  = 0;
}

// 几何计算（绘制、命中、查询与滚动条共用唯一真相）
struct PropGeo {
    alg_rect body{};
    alg_rect inner{};
    alg_rect grid{};
    alg_rect sb_track{};
    alg_rect sb_thumb{};
    float    border_inset = 3.0f;
    float    pitch        = 17.0f;
    float    gutter_w     = 0.0f; // 含分组时为 16px，纯平列表时为 0px
    float    name_col     = 88.0f;
    int32_t  visible_rows = 0;
    int32_t  max_scroll   = 0;
    bool     has_sb       = false;
    std::vector<int32_t> vis;
};

float prop_pitch(alg_widget self) {
    const float h = style_num(self, ALGUI_STYLE_PROP_ROW_HEIGHT, 17.0f);
    return h >= 12.0f ? std::floor(h + 0.5f) : 12.0f;
}

int32_t prop_border_style(alg_widget self) {
    return static_cast<int32_t>(style_num(self, ALGUI_STYLE_PROP_BORDER_STYLE, 0.0f) + 0.5f);
}

// 缩进只影响显示名称，每层增加两个空格，逻辑名称保持不变。
std::string prop_display_name(const PropRow& row) {
    if (row.indent <= 0) return row.name;
    std::string out(static_cast<size_t>(row.indent) * 2u, ' ');
    out += row.name;
    return out;
}

void prop_measure_name_col(alg_widget self, PropGridState& s) {
    if (!s.name_w_dirty) return;
    s.name_w_dirty = false;
    alg_window win = alg_widget_window(self);
    float best = 0.0f;
    for (const PropRow& r : s.rows) {
        if (r.kind == ALGUI_PROP_CATEGORY) continue;
        const std::string disp = prop_display_name(r);
        const alg_size sz = win != 0
            ? alg_window_measure_text(win, self, disp.c_str(), 0.0f)
            : alg_size{static_cast<float>(disp.size()) * 6.0f, 12.0f};
        if (sz.w > best) best = sz.w;
    }
    s.auto_name_w = best > 0.0f ? std::ceil(best) + 4.0f : 88.0f;
}

PropGeo prop_layout(alg_widget self, PropGridState& s) {
    PropGeo g{};
    g.body = alg_widget_get_bounds(self);
    g.border_inset = prop_border_style(self) == 0 ? 3.0f : 1.0f;
    g.inner = alg_rect{
        g.body.x + g.border_inset,
        g.body.y + g.border_inset,
        std::max(0.0f, g.body.w - g.border_inset * 2.0f),
        std::max(0.0f, g.body.h - g.border_inset * 2.0f)
    };
    g.pitch = prop_pitch(self);
    g.vis = prop_visible_rows(s);
    g.gutter_w = prop_has_categories(s) ? kGutterW : 0.0f;
    g.visible_rows = g.inner.h >= g.pitch ? static_cast<int32_t>(std::floor(g.inner.h / g.pitch)) : 1;
    const int32_t total = static_cast<int32_t>(g.vis.size());
    g.max_scroll = total > g.visible_rows ? (total - g.visible_rows) : 0;
    if (s.scroll_row > g.max_scroll) s.scroll_row = g.max_scroll;
    if (s.scroll_row < 0) s.scroll_row = 0;

    g.has_sb = (g.max_scroll > 0) && (g.inner.w > kScrollBarW + 40.0f);
    const float sb_w = g.has_sb ? kScrollBarW : 0.0f;
    g.grid = alg_rect{g.inner.x, g.inner.y, std::max(0.0f, g.inner.w - sb_w), g.inner.h};

    if (g.has_sb) {
        g.sb_track = alg_rect{g.grid.x + g.grid.w, g.inner.y, sb_w, g.inner.h};
        const float ratio = static_cast<float>(g.visible_rows) / static_cast<float>(std::max(1, total));
        const float min_thumb = 24.0f;
        const float track_pad = 4.0f;
        const float usable = std::max(0.0f, g.sb_track.h - track_pad * 2.0f);
        const float thumb_h = clamp_float(usable * ratio, std::min(min_thumb, usable), usable);
        const float t = g.max_scroll > 0 ? static_cast<float>(s.scroll_row) / static_cast<float>(g.max_scroll) : 0.0f;
        const float thumb_y = g.sb_track.y + track_pad + (usable - thumb_h) * t;
        const float thumb_w = (s.sb_hover || s.sb_dragging) ? 6.0f : 3.0f;
        g.sb_thumb = alg_rect{
            g.sb_track.x + std::floor((sb_w - thumb_w) * 0.5f),
            thumb_y,
            thumb_w,
            thumb_h
        };
    }

    const float content_w = std::max(0.0f, g.grid.w - g.gutter_w);
    const float fixed_col = style_num(self, ALGUI_STYLE_PROP_NAME_WIDTH, 0.0f);
    const float half = std::floor(content_w * 0.5f);
    if (fixed_col > 0.5f) {
        g.name_col = clamp_float(std::floor(fixed_col + 0.5f), 24.0f, std::max(24.0f, content_w - 32.0f));
    } else {
        prop_measure_name_col(self, s);
        g.name_col = clamp_float(s.auto_name_w, 24.0f, std::max(24.0f, half));
    }
    return g;
}

bool prop_row_rect_window(alg_widget self, PropGridState& s, int32_t row, alg_rect& out) {
    if (row < 0 || row >= static_cast<int32_t>(s.rows.size())) return false;
    const PropGeo g = prop_layout(self, s);
    const int32_t vpos = prop_find_visible_pos(g.vis, row);
    if (vpos < 0) return false;
    const float top = g.grid.y + static_cast<float>(vpos - s.scroll_row) * g.pitch;
    out = alg_rect{g.grid.x, top, g.grid.w, g.pitch};
    return true;
}

bool prop_button_rect_window(alg_widget self, PropGridState& s, int32_t row, alg_rect& out) {
    if (row < 0 || row >= static_cast<int32_t>(s.rows.size())) return false;
    const PropRow& r = s.rows[static_cast<size_t>(row)];
    if (r.kind == ALGUI_PROP_CATEGORY) return false;
    if ((r.flags & ALGUI_PROP_FLAG_READ_ONLY) != 0u) return false;
    if (prop_button_kind(r.kind) == 0) return false;
    const PropGeo g = prop_layout(self, s);
    const int32_t vpos = prop_find_visible_pos(g.vis, row);
    if (vpos < 0) return false;
    const float top = g.grid.y + static_cast<float>(vpos - s.scroll_row) * g.pitch;
    if (top + g.pitch <= g.grid.y || top >= g.grid.y + g.grid.h) return false;
    const float btn_w = g.pitch;
    const float btn_h = g.pitch - 1.0f;
    if (g.grid.w <= g.gutter_w + g.name_col + btn_w + 4.0f) return false;
    out = alg_rect{g.grid.x + g.grid.w - btn_w, top, btn_w, btn_h};
    return true;
}

// 内联编辑框与提交/取消
void prop_hide_edit(PropGridState& s) {
    s.edit_row = -1;
    if (s.edit != 0) alg_widget_set_visible(s.edit, 0);
}

void prop_reposition_edit(alg_widget self, PropGridState& s) {
    if (s.edit == 0 || s.edit_row < 0 || s.edit_row >= static_cast<int32_t>(s.rows.size())) return;
    const PropGeo g = prop_layout(self, s);
    const int32_t vpos = prop_find_visible_pos(g.vis, s.edit_row);
    if (vpos < 0) {
        alg_widget_set_visible(s.edit, 0);
        return;
    }
    const float top = g.grid.y + static_cast<float>(vpos - s.scroll_row) * g.pitch;
    if (top < g.grid.y || top + g.pitch > g.grid.y + g.grid.h + 1.0f) {
        alg_widget_set_visible(s.edit, 0);
        return;
    }
    const PropRow& r = s.rows[static_cast<size_t>(s.edit_row)];
    const float right_cut = (r.kind == ALGUI_PROP_TEXT_ELLIPSIS) ? g.pitch : 0.0f;
    const float ex = g.grid.x + g.gutter_w + g.name_col + 1.0f;
    const float ew = std::max(12.0f, g.grid.w - g.gutter_w - g.name_col - 1.0f - right_cut);
    const alg_rect er{ex, top, ew, std::max(10.0f, g.pitch - 1.0f)};
    alg_widget_set_bounds(s.edit, &er);
}

void prop_commit_edit_internal(alg_widget self, PropGridState& s, bool return_focus) {
    if (s.edit_row < 0 || s.edit == 0) return;
    const int32_t row = s.edit_row;
    const char* txt = alg_widget_get_text(s.edit);
    std::string next = txt != nullptr ? txt : "";
    const std::string orig = s.edit_original;
    prop_hide_edit(s);
    if (return_focus) alg_widget_set_focus(self);
    if (row >= 0 && row < static_cast<int32_t>(s.rows.size())) {
        PropRow& r = s.rows[static_cast<size_t>(row)];
        if (next != orig) {
            r.value = next;
            if (s.on_change != nullptr) {
                s.on_change(self, row, r.value.c_str(), r.color_argb, s.change_user);
            }
        }
    }
    alg_widget_invalidate(self);
}

void prop_cancel_edit_internal(alg_widget self, PropGridState& s) {
    if (s.edit_row < 0) return;
    prop_hide_edit(s);
    alg_widget_set_focus(self);
    alg_widget_invalidate(self);
}

alg_widget prop_ensure_edit(alg_widget self, PropGridState& s) {
    if (s.edit != 0) return s.edit;
    const alg_rect r{0.0f, 0.0f, 10.0f, 10.0f};
    alg_widget e = alg_widget_create_ex(self, ALGUI_CLASS_EDIT_BOX, &r);
    if (e == 0) return 0;
    alg_widget_set_visible(e, 0);
    alg_widget_set_style_number(e, ALG_STYLE_BORDER_WIDTH, 0.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(e, ALG_STYLE_BORDER_RADIUS, 0.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(e, ALG_STYLE_PADDING_X, 4.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(e, ALG_STYLE_PADDING_Y, 0.0f, ALG_STYLE_ANY_STATE);

    alg_widget_on_key(e, [](alg_widget /*w*/, int32_t key, int32_t, int32_t, int32_t, void* user) -> int32_t {
        auto grid = alg_widget_from_user(user);
        auto* st = prop_of(grid);
        if (st == nullptr || st->edit_row < 0) return 0;
        if (key == ALG_KEY_ENTER) {
            prop_commit_edit_internal(grid, *st, true);
            return 1;
        }
        if (key == ALG_KEY_ESCAPE) {
            prop_cancel_edit_internal(grid, *st);
            return 1;
        }
        return 0;
    }, alg_widget_to_user(self));

    alg_widget_on_focus(e, [](alg_widget w, int32_t focused, void* user) {
        if (focused != 0) return;
        auto grid = alg_widget_from_user(user);
        auto* st = prop_of(grid);
        if (st == nullptr || st->edit_entering != 0) return;
        if (st->opening_context_menu || algui_popup_top() != 0) return;
        if (st->edit_row < 0 || st->edit != w) return;
        prop_commit_edit_internal(grid, *st, false);
    }, alg_widget_to_user(self));

    algui_edit_box_on_context_menu(e, [](alg_widget /*w*/, float wx, float wy, void* user) -> int32_t {
        auto grid = alg_widget_from_user(user);
        auto* st = prop_of(grid);
        if (st == nullptr || st->on_context_menu == nullptr) return 0;
        const int32_t row = st->edit_row >= 0 ? st->edit_row : st->selected;
        st->opening_context_menu = true;
        const int32_t handled = st->on_context_menu(grid, row, wx, wy, st->context_menu_user);
        st->opening_context_menu = false;
        return handled != 0 ? 1 : 0;
    }, alg_widget_to_user(self));

    s.edit = e;
    return e;
}

void prop_sync_edit_style(alg_widget self, alg_widget e) {
    const alg_color cell_bg = style_color(self, ALGUI_STYLE_PROP_CELL_BG, kClassicCellBg);
    const alg_color val_fg  = style_color(self, ALGUI_STYLE_PROP_VALUE_COLOR, kClassicValue);
    const alg_color acc_c   = style_color(self, ALGUI_STYLE_PROP_ACCENT, kModernAccentDef);
    const bool modern       = prop_border_style(self) != 0;
    const alg_color sel_c   = modern ? alg_color{acc_c.r, acc_c.g, acc_c.b, 120}
                                     : alg_color{0, 96, 192, 160};
    alg_widget_set_style_color_all(e, ALG_STYLE_BACKGROUND, cell_bg);
    alg_widget_set_style_color_all(e, ALG_STYLE_TEXT_COLOR, val_fg);
    alg_widget_set_style_color_all(e, ALGUI_STYLE_CARET_COLOR, modern ? acc_c : val_fg);
    alg_widget_set_style_color_all(e, ALGUI_STYLE_SELECTION_COLOR, sel_c);
    alg_widget_set_style_number(e, ALGUI_STYLE_SELECTION_KEEP_ON_BLUR, 1.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_color_all(e, ALGUI_STYLE_SELECTION_BLURRED_COLOR,
                                   alg_color{sel_c.r, sel_c.g, sel_c.b,
                                             static_cast<uint8_t>(sel_c.a * 2 / 3)});
    alg_widget_set_font_size(e, style_num(self, ALG_STYLE_FONT_SIZE, 12.0f));
    const char* fam = alg_widget_style_string(self, ALG_STYLE_FONT_FAMILY, "", ALG_STYLE_ANY_STATE);
    if (fam != nullptr && fam[0] != '\0') alg_widget_set_font_family(e, fam);
}

void prop_scroll_into_view(alg_widget self, PropGridState& s, int32_t row) {
    if (row < 0 || row >= static_cast<int32_t>(s.rows.size())) return;
    const PropGeo g = prop_layout(self, s);
    const int32_t vpos = prop_find_visible_pos(g.vis, row);
    if (vpos < 0) return;
    if (vpos < s.scroll_row) {
        s.scroll_row = vpos;
    } else if (vpos >= s.scroll_row + g.visible_rows) {
        s.scroll_row = vpos - g.visible_rows + 1;
    }
    if (s.scroll_row > g.max_scroll) s.scroll_row = g.max_scroll;
    if (s.scroll_row < 0) s.scroll_row = 0;
}

void prop_select_row(alg_widget self, PropGridState& s, int32_t row, bool scroll) {
    const int32_t total = static_cast<int32_t>(s.rows.size());
    if (row < -1) row = -1;
    if (row >= total) row = total - 1;
    if (s.edit_row >= 0 && s.edit_row != row) {
        prop_commit_edit_internal(self, s, false);
    }
    prop_close_popup(s);
    const bool changed = (s.selected != row);
    s.selected = row;
    if (scroll && row >= 0) prop_scroll_into_view(self, s, row);
    alg_widget_invalidate(self);
    if (changed && s.on_select != nullptr) {
        s.on_select(self, row, s.select_user);
    }
}

void prop_toggle_category(alg_widget self, PropGridState& s, int32_t row) {
    if (row < 0 || row >= static_cast<int32_t>(s.rows.size())) return;
    PropRow& r = s.rows[static_cast<size_t>(row)];
    if (r.kind != ALGUI_PROP_CATEGORY) return;
    if (s.edit_row >= 0) prop_commit_edit_internal(self, s, false);
    prop_close_popup(s);
    r.flags ^= ALGUI_PROP_FLAG_COLLAPSED;
    // 若当前选中行被折叠隐藏了，把选中回收到这个分组头
    const std::vector<int32_t> vis = prop_visible_rows(s);
    if (s.selected >= 0 && prop_find_visible_pos(vis, s.selected) < 0) {
        s.selected = row;
        if (s.on_select != nullptr) s.on_select(self, row, s.select_user);
    }
    alg_widget_invalidate(self);
}

int32_t prop_begin_edit_internal(alg_widget self, PropGridState& s, int32_t row) {
    if (row < 0 || row >= static_cast<int32_t>(s.rows.size())) return 0;
    const PropRow& r = s.rows[static_cast<size_t>(row)];
    if (r.kind == ALGUI_PROP_CATEGORY) return 0;
    if ((r.flags & ALGUI_PROP_FLAG_READ_ONLY) != 0u) return 0;
    if (!prop_is_inline_editable(r.kind)) return 0;
    prop_close_popup(s);
    if (s.selected != row) {
        prop_select_row(self, s, row, true);
    } else {
        prop_scroll_into_view(self, s, row);
    }
    alg_widget e = prop_ensure_edit(self, s);
    if (e == 0) return 0;
    prop_sync_edit_style(self, e);
    s.edit_entering = 1;
    s.edit_row = row;
    s.edit_original = r.value;
    prop_reposition_edit(self, s);
    alg_widget_set_text(e, r.value.c_str());
    alg_widget_set_visible(e, 1);
    algui_edit_box_focus(e);
    algui_edit_box_select_all(e);
    s.edit_entering = 0;
    alg_widget_invalidate(self);
    return 1;
}

// 经典和圆角两种调色板。
constexpr int32_t kClrDefaultIdx = -3;
constexpr int32_t kClrCustomIdx  = -2;
constexpr int32_t kClrInvalidIdx = -1;

// 经典几何（border_style == 0）
constexpr int32_t kClassicClrCols   = 7;
constexpr int32_t kClassicClrRows   = 5;
constexpr float   kClassicClrBox    = 18.0f;
constexpr float   kClassicClrMargin = 3.0f;
constexpr float   kClassicClrStripH = 22.0f;

// 圆角调色板的色块几何。
constexpr int32_t kModernClrCols    = 8;
constexpr int32_t kModernClrRows    = 4;
constexpr float   kModernClrTile    = 24.0f;
constexpr float   kModernClrGap     = 5.0f;
constexpr float   kModernClrPad     = 12.0f;
constexpr float   kModernClrHeaderH = 32.0f;
constexpr float   kModernClrStripH  = 26.0f;

struct ColorPopupState {
    uint32_t    magic = 0;
    alg_widget grid =  0;
    int32_t     row  = -1;
    bool        modern = false;
    bool        allow_default = false;
    bool        transparent_default = false;
    uint32_t    initial_color = 0u;
    int32_t     chosen = kClrInvalidIdx;
    int32_t     hover  = kClrInvalidIdx;
    alg_color   bg{34, 34, 46, 255};
    alg_color   border{74, 76, 102, 255};
    alg_color   text{236, 238, 248, 255};
    alg_color   muted{154, 158, 182, 255};
    alg_color   pill_bg{46, 48, 64, 255};
    alg_color   pill_hover{62, 64, 86, 255};
    alg_color   accent{156, 114, 255, 255};

    // 更新选中环和色块缩放，收敛后停止。
    alg_spring  ring_x{};
    alg_spring  ring_y{};
    alg_spring  ring_scale{};
    alg_spring  ring_alpha{};
    alg_spring  swatch_scale[32]{};
    int32_t     ring_target_idx = kClrInvalidIdx;
    int32_t     ring_color_idx  = kClrInvalidIdx;
    bool        ring_initialized = false;
};

void color_popup_init_springs(ColorPopupState& cs) {
    alg_spring_init(&cs.ring_x, 0.0f, 0.24f, 0.62f);
    alg_spring_init(&cs.ring_y, 0.0f, 0.24f, 0.62f);
    alg_spring_init(&cs.ring_scale, 1.0f, 0.22f, 0.48f);
    alg_spring_init(&cs.ring_alpha, 0.0f, 0.16f, 0.90f);
    for (int32_t i = 0; i < 32; ++i) {
        alg_spring_init(&cs.swatch_scale[i], 1.0f, 0.14f, 0.78f);
    }
    cs.ring_target_idx = kClrInvalidIdx;
    cs.ring_color_idx  = kClrInvalidIdx;
    cs.ring_initialized = false;
}

ColorPopupState* color_popup_of(alg_widget w) {
    return static_cast<ColorPopupState*>(state_of(w, kColorPopupMagic));
}

void draw_3d_rect(alg_canvas* canvas, const alg_rect& r, alg_color tl, alg_color br) {
    const alg_rect top{r.x, r.y, r.w, 1.0f};
    const alg_rect left{r.x, r.y, 1.0f, r.h};
    const alg_rect bot{r.x, r.y + r.h - 1.0f, r.w, 1.0f};
    const alg_rect right{r.x + r.w - 1.0f, r.y, 1.0f, r.h};
    alg_canvas_fill_rect(canvas, &top, tl);
    alg_canvas_fill_rect(canvas, &left, tl);
    alg_canvas_fill_rect(canvas, &bot, br);
    alg_canvas_fill_rect(canvas, &right, br);
}

void draw_1px_box(alg_canvas* canvas, const alg_rect& r, alg_color c) {
    draw_3d_rect(canvas, r, c, c);
}

alg_rect color_popup_cell_rect(const ColorPopupState& cs, const alg_rect& body, int32_t idx) {
    if (!cs.modern) {
        const float inner_w = static_cast<float>(kClassicClrCols) * kClassicClrBox;
        const float def_h   = cs.allow_default ? (kClassicClrStripH + kClassicClrMargin) : 0.0f;
        if (idx == kClrDefaultIdx) {
            return alg_rect{body.x + kClassicClrMargin, body.y + kClassicClrMargin, inner_w, kClassicClrStripH};
        }
        if (idx == kClrCustomIdx) {
            const float y = body.y + kClassicClrMargin + def_h
                          + static_cast<float>(kClassicClrRows) * kClassicClrBox + kClassicClrMargin;
            return alg_rect{body.x + kClassicClrMargin, y, inner_w, kClassicClrStripH};
        }
        if (idx < 0 || idx >= 32) return alg_rect{};
        const int32_t r = idx / kClassicClrCols;
        const int32_t c = idx % kClassicClrCols;
        return alg_rect{
            body.x + kClassicClrMargin + static_cast<float>(c) * kClassicClrBox,
            body.y + kClassicClrMargin + def_h + static_cast<float>(r) * kClassicClrBox,
            kClassicClrBox,
            kClassicClrBox
        };
    }

    // 8 × 4 圆形色块。
    const float grid_w = static_cast<float>(kModernClrCols) * kModernClrTile
                       + static_cast<float>(kModernClrCols - 1) * kModernClrGap;
    const float grid_h = static_cast<float>(kModernClrRows) * kModernClrTile
                       + static_cast<float>(kModernClrRows - 1) * kModernClrGap;
    const float after_hdr = body.y + kModernClrPad + kModernClrHeaderH + 8.0f;
    const float def_h = cs.allow_default ? (kModernClrStripH + 8.0f) : 0.0f;
    if (idx == kClrDefaultIdx) {
        return alg_rect{body.x + kModernClrPad, after_hdr, grid_w, kModernClrStripH};
    }
    const float grid_y = after_hdr + def_h;
    if (idx == kClrCustomIdx) {
        return alg_rect{body.x + kModernClrPad, grid_y + grid_h + 10.0f, grid_w, kModernClrStripH};
    }
    if (idx < 0 || idx >= 32) return alg_rect{};
    const int32_t r = idx / kModernClrCols;
    const int32_t c = idx % kModernClrCols;
    return alg_rect{
        body.x + kModernClrPad + static_cast<float>(c) * (kModernClrTile + kModernClrGap),
        grid_y + static_cast<float>(r) * (kModernClrTile + kModernClrGap),
        kModernClrTile,
        kModernClrTile
    };
}

int32_t color_popup_hit(const ColorPopupState& cs, const alg_rect& body, float lx, float ly) {
    const float wx = body.x + lx;
    const float wy = body.y + ly;
    auto inside = [&](const alg_rect& r) {
        return wx >= r.x && wx < r.x + r.w && wy >= r.y && wy < r.y + r.h;
    };
    if (cs.allow_default && inside(color_popup_cell_rect(cs, body, kClrDefaultIdx))) {
        return kClrDefaultIdx;
    }
    if (inside(color_popup_cell_rect(cs, body, kClrCustomIdx))) {
        return kClrCustomIdx;
    }
    for (int32_t i = 0; i < 32; ++i) {
        if (inside(color_popup_cell_rect(cs, body, i))) return i;
    }
    return kClrInvalidIdx;
}

void color_popup_commit(alg_widget /*self*/, ColorPopupState& cs, int32_t idx) {
    alg_widget grid = cs.grid;
    const int32_t row = cs.row;
    auto* gs = prop_of(grid);
    if (gs == nullptr) return;
    prop_close_popup(*gs);
    if (row < 0 || row >= static_cast<int32_t>(gs->rows.size())) return;
    if (idx == kClrCustomIdx) {
        if (gs->on_action != nullptr) gs->on_action(grid, row, gs->action_user);
        return;
    }
    uint32_t next_color = ALGUI_PROP_COLOR_DEFAULT;
    if (idx >= 0 && idx < 32) {
        next_color = kClassicColors[idx].rgb;
    } else if (idx != kClrDefaultIdx) {
        return;
    }
    PropRow& r = gs->rows[static_cast<size_t>(row)];
    const bool transp = (r.flags & ALGUI_PROP_FLAG_COLOR_TRANSPARENT) != 0u;
    const bool changed = (r.color_argb != next_color);
    r.color_argb = next_color;
    r.value = classic_color_name(next_color, transp);
    alg_widget_set_focus(grid);
    alg_widget_invalidate(grid);
    if (changed && gs->on_change != nullptr) {
        gs->on_change(grid, row, r.value.c_str(), r.color_argb, gs->change_user);
    }
}

int32_t color_popup_active_ring_idx(const ColorPopupState& cs) {
    if (cs.hover >= 0 && cs.hover < 32) return cs.hover;
    if (cs.chosen >= 0 && cs.chosen < 32) return cs.chosen;
    return kClrInvalidIdx;
}

void color_popup_sync_springs(ColorPopupState& cs, const alg_rect& body, bool snap_only) {
    if (!cs.modern) return;
    for (int32_t i = 0; i < 32; ++i) {
        const float want = (i == cs.hover) ? 1.12f : 1.0f;
        if (snap_only) alg_spring_snap(&cs.swatch_scale[i], want);
        else alg_spring_set_target(&cs.swatch_scale[i], want);
    }
    const int32_t active = color_popup_active_ring_idx(cs);
    if (active >= 0) {
        const alg_rect rc = color_popup_cell_rect(cs, body, active);
        const float tx = (rc.x - body.x) + rc.w * 0.5f;
        const float ty = (rc.y - body.y) + rc.h * 0.5f;
        cs.ring_color_idx = active;
        if (snap_only || !cs.ring_initialized) {
            alg_spring_snap(&cs.ring_x, tx);
            alg_spring_snap(&cs.ring_y, ty);
            alg_spring_snap(&cs.ring_scale, 1.0f);
            alg_spring_snap(&cs.ring_alpha, 1.0f);
            cs.ring_target_idx = active;
            cs.ring_initialized = true;
        } else {
            if (cs.ring_alpha.value < 0.05f) {
                alg_spring_snap(&cs.ring_x, tx);
                alg_spring_snap(&cs.ring_y, ty);
            } else {
                alg_spring_set_target(&cs.ring_x, tx);
                alg_spring_set_target(&cs.ring_y, ty);
            }
            if (active != cs.ring_target_idx) {
                alg_spring_set_target(&cs.ring_scale, 1.0f);
                alg_spring_impulse(&cs.ring_scale, 3.2f);
                cs.ring_target_idx = active;
            }
            alg_spring_set_target(&cs.ring_alpha, 1.0f);
        }
    } else {
        if (snap_only || !cs.ring_initialized) {
            alg_spring_snap(&cs.ring_scale, 1.0f);
            alg_spring_snap(&cs.ring_alpha, 0.0f);
            cs.ring_target_idx = kClrInvalidIdx;
            cs.ring_initialized = true;
        } else {
            alg_spring_set_target(&cs.ring_alpha, 0.0f);
            cs.ring_target_idx = kClrInvalidIdx;
        }
    }
}

int32_t ALG_CALL color_popup_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                         void* /*user*/) {
    if (event == ALG_WE_INIT) {
        void* raw = alg_widget_user_data(self);
        if (raw == nullptr) return 0;
        auto* cs = new (raw) ColorPopupState();
        cs->magic = kColorPopupMagic;
        color_popup_init_springs(*cs);
        return 1;
    }
    ColorPopupState* cs = color_popup_of(self);
    if (cs == nullptr) return 0;

    switch (event) {
        case ALG_WE_DESTROY:
            cs->~ColorPopupState();
            return 1;

        case ALG_WE_TICK: {
            if (!cs->modern || !cs->ring_initialized) return 0;
            const float dt = info != nullptr ? std::max(0.0f, info->delta) : 0.0f;
            bool moving = false;
            bool stepped = false;
            auto step_one = [&](alg_spring& sp) {
                if (alg_spring_is_active(&sp) != 0) {
                    stepped = true;
                    if (alg_spring_step(&sp, dt) != 0) moving = true;
                }
            };
            step_one(cs->ring_x);
            step_one(cs->ring_y);
            step_one(cs->ring_scale);
            step_one(cs->ring_alpha);
            for (int32_t i = 0; i < 32; ++i) {
                step_one(cs->swatch_scale[i]);
            }
            if (stepped) alg_widget_invalidate(self);
            if (moving) {
                alg_widget_request_frame(self, 16.0f);
                return 1;
            }
            return 0;
        }

        case ALG_WE_PAINT: {
            if (info == nullptr || info->canvas == nullptr) return 0;
            alg_canvas* canvas = info->canvas;
            const alg_rect body = alg_widget_get_bounds(self);

            if (!cs->modern) {
                // 经典 Win98 3D 调色板（1:1 保留）
                const alg_color face  {240, 240, 240, 255};
                const alg_color hi    {255, 255, 255, 255};
                const alg_color sh    {128, 128, 128, 255};
                const alg_color dk    { 64,  64,  64, 255};
                const alg_color selbg {226, 232, 244, 255};
                const alg_color txt   {  0,   0,   0, 255};
                alg_canvas_fill_rect(canvas, &body, face);
                draw_3d_rect(canvas, body, hi, dk);

                auto draw_strip = [&](int32_t idx, const char* label) {
                    const alg_rect rc = color_popup_cell_rect(*cs, body, idx);
                    const bool hot = (cs->hover == idx);
                    const bool chosen = (cs->chosen == idx);
                    if (chosen && !hot) alg_canvas_fill_rect(canvas, &rc, selbg);
                    if (hot) draw_3d_rect(canvas, rc, hi, sh);
                    else if (chosen) draw_3d_rect(canvas, rc, sh, hi);
                    else draw_1px_box(canvas, alg_rect{rc.x + 2.0f, rc.y + 2.0f, rc.w - 4.0f, rc.h - 4.0f}, sh);
                    alg_canvas_draw_text(canvas, self, label, &rc, txt, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE);
                };

                if (cs->allow_default) {
                    draw_strip(kClrDefaultIdx, cs->transparent_default ? kColorTransparent : kColorDefault);
                }
                for (int32_t i = 0; i < 32; ++i) {
                    const alg_rect rc = color_popup_cell_rect(*cs, body, i);
                    const bool hot = (cs->hover == i);
                    const bool chosen = (cs->chosen == i);
                    if (chosen && !hot) alg_canvas_fill_rect(canvas, &rc, hi);
                    if (hot) draw_3d_rect(canvas, rc, hi, sh);
                    else if (chosen) draw_3d_rect(canvas, rc, sh, hi);
                    const alg_rect sw{rc.x + 3.0f, rc.y + 3.0f, rc.w - 6.0f, rc.h - 6.0f};
                    alg_canvas_fill_rect(canvas, &sw, rgb_to_alg_color(kClassicColors[i].rgb));
                    draw_1px_box(canvas, sw, sh);
                }
                draw_strip(kClrCustomIdx, kColorOtherDots);
                return 1;
            }

            // 首帧立即吸附到初始选中色块，保证无帧推进时的静态截屏也能清晰呈现同心环
            if (!cs->ring_initialized) {
                color_popup_sync_springs(*cs, body, true);
            }

            // 绘制圆角调色板。
            const bool dark_pop = algui::extras::is_dark_surface(cs->bg);
            alg_canvas_fill_round_rect(canvas, &body, 10.0f, cs->bg);
            const alg_rect frame_r{body.x + 0.5f, body.y + 0.5f, body.w - 1.0f, body.h - 1.0f};
            alg_canvas_stroke_round_rect(canvas, &frame_r, 10.0f, cs->border, 1.0f);

            // 预览栏显示色点、名称和十六进制色值。
            uint32_t prev_clr = cs->initial_color;
            if (cs->hover >= 0 && cs->hover < 32) prev_clr = kClassicColors[cs->hover].rgb;
            else if (cs->hover == kClrDefaultIdx) prev_clr = ALGUI_PROP_COLOR_DEFAULT;
            const bool is_special = (prev_clr == ALGUI_PROP_COLOR_DEFAULT || prev_clr == ALGUI_PROP_COLOR_UNSET);
            const float hdr_y = body.y + kModernClrPad;
            const float hdr_cy = hdr_y + kModernClrHeaderH * 0.5f;

            const float prev_r = 8.5f;
            const float prev_cx = body.x + kModernClrPad + prev_r + 2.5f;
            const alg_rect prev_dot{prev_cx - prev_r, hdr_cy - prev_r, prev_r * 2.0f, prev_r * 2.0f};
            if (is_special) {
                alg_canvas_fill_ellipse(canvas, &prev_dot, cs->pill_bg);
                alg_canvas_stroke_round_rect(canvas, &prev_dot, prev_r, cs->border, 1.0f);
            } else {
                const alg_color prev_c = rgb_to_alg_color(prev_clr);
                const alg_color prev_ring_c = swatch_ring_color(prev_c, cs->accent, dark_pop);
                const float outer_r = prev_r + 2.5f;
                const alg_rect prev_ring{prev_cx - outer_r, hdr_cy - outer_r, outer_r * 2.0f, outer_r * 2.0f};
                alg_canvas_stroke_round_rect(canvas, &prev_ring, outer_r, color_with_alpha(prev_ring_c, 0.52f), 1.3f);
                alg_canvas_fill_ellipse(canvas, &prev_dot, prev_c);
                draw_swatch_contrast_rim(canvas, prev_dot, prev_r, prev_c, dark_pop);
            }

            char hex_buf[16];
            if (prev_clr == ALGUI_PROP_COLOR_DEFAULT) std::snprintf(hex_buf, sizeof(hex_buf), "DEFAULT");
            else if (prev_clr == ALGUI_PROP_COLOR_UNSET) std::snprintf(hex_buf, sizeof(hex_buf), "UNSET");
            else std::snprintf(hex_buf, sizeof(hex_buf), "#%06X", static_cast<unsigned>(prev_clr & 0x00FFFFFFu));

            const float pill_w = 72.0f;
            const float pill_h = 22.0f;
            const alg_rect hex_pill{body.x + body.w - kModernClrPad - pill_w,
                                    hdr_cy - pill_h * 0.5f, pill_w, pill_h};
            if (is_special) {
                alg_canvas_fill_round_rect(canvas, &hex_pill, pill_h * 0.5f, cs->pill_bg);
                alg_canvas_stroke_round_rect(canvas, &hex_pill, pill_h * 0.5f,
                                             color_with_alpha(cs->border, 0.85f), 1.0f);
                alg_canvas_draw_text_sized(canvas, self, hex_buf, &hex_pill, cs->muted,
                                           ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 10.0f);
            } else {
                const alg_color prev_c = rgb_to_alg_color(prev_clr);
                const alg_color pill_tint = swatch_pill_tint_color(prev_c, cs->muted, dark_pop);
                const alg_color pill_txt = swatch_pill_text_color(prev_c, dark_pop);
                alg_canvas_fill_round_rect(canvas, &hex_pill, pill_h * 0.5f,
                                           color_with_alpha(pill_tint, dark_pop ? 0.22f : 0.14f));
                alg_canvas_stroke_round_rect(canvas, &hex_pill, pill_h * 0.5f,
                                             color_with_alpha(pill_tint, dark_pop ? 0.68f : 0.60f), 1.0f);
                alg_canvas_draw_text_sized(canvas, self, hex_buf, &hex_pill, pill_txt,
                                           ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 10.5f);
            }

            const char* cname = classic_color_name(prev_clr, cs->transparent_default);
            const float name_x = prev_cx + prev_r + 10.0f;
            const alg_rect name_r{name_x, hdr_y, std::max(0.0f, hex_pill.x - 6.0f - name_x), kModernClrHeaderH};
            alg_canvas_draw_text_weighted(canvas, self, cname, &name_r, cs->text,
                                          ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 600);

            const alg_rect sep{body.x + kModernClrPad, hdr_y + kModernClrHeaderH + 2.0f,
                               body.w - kModernClrPad * 2.0f, 1.0f};
            alg_canvas_fill_rect(canvas, &sep, color_with_alpha(cs->border, 0.55f));

            auto draw_modern_pill = [&](int32_t idx, const char* label) {
                const alg_rect rc = color_popup_cell_rect(*cs, body, idx);
                const bool hot = (cs->hover == idx);
                const bool chosen = (cs->chosen == idx);
                alg_color fill = hot ? cs->pill_hover : cs->pill_bg;
                if (chosen && !hot) {
                    fill = blend_color(cs->pill_bg, cs->accent, dark_pop ? 0.20f : 0.11f);
                }
                alg_canvas_fill_round_rect(canvas, &rc, 6.0f, fill);
                const alg_rect sr{rc.x + 0.5f, rc.y + 0.5f, rc.w - 1.0f, rc.h - 1.0f};
                alg_canvas_stroke_round_rect(canvas, &sr, 6.0f,
                                             (hot || chosen) ? cs->accent : cs->border,
                                             (hot || chosen) ? 1.5f : 1.0f);
                if (chosen) {
                    const float dy = rc.y + rc.h * 0.5f;
                    const alg_rect dot{rc.x + 10.0f, dy - 3.0f, 6.0f, 6.0f};
                    alg_canvas_fill_ellipse(canvas, &dot, cs->accent);
                }
                alg_canvas_draw_text(canvas, self, label, &rc, cs->text, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE);
            };

            if (cs->allow_default) {
                draw_modern_pill(kClrDefaultIdx, cs->transparent_default ? kColorTransparent : kColorDefault);
            }

            // 2) 8×4 圆形色块（悬停弹簧缩放微抬升 + 选中色块中心高对比圆点）
            const int32_t active_ring = color_popup_active_ring_idx(*cs);
            for (int32_t i = 0; i < 32; ++i) {
                const alg_rect rc = color_popup_cell_rect(*cs, body, i);
                const float cx = rc.x + rc.w * 0.5f;
                const float cy = rc.y + rc.h * 0.5f;
                const bool chosen = (cs->chosen == i);
                const float sc = clamp_float(cs->swatch_scale[i].value, 0.90f, 1.24f);
                const alg_color sw_clr = rgb_to_alg_color(kClassicColors[i].rgb);
                const float base_r = chosen ? 8.8f : 8.2f;

                // 悬停抬升微阴影
                if (sc > 1.02f) {
                    const float lift = clamp_float((sc - 1.0f) / 0.12f, 0.0f, 1.0f);
                    const float sh_r = base_r * sc + 0.6f;
                    const alg_rect sh_rc{cx - sh_r, cy - sh_r + 1.6f, sh_r * 2.0f, sh_r * 2.0f};
                    alg_canvas_fill_ellipse(canvas, &sh_rc,
                                            alg_color{0, 0, 0, static_cast<uint8_t>((dark_pop ? 72.0f : 38.0f) * lift)});
                }

                // 悬停其他色块时保留选中项的外环。
                if (chosen && active_ring != i) {
                    const float rest_r = 11.8f;
                    const alg_rect rest_rc{cx - rest_r, cy - rest_r, rest_r * 2.0f, rest_r * 2.0f};
                    const alg_color rest_c = swatch_ring_color(sw_clr, cs->accent, dark_pop);
                    alg_canvas_stroke_round_rect(canvas, &rest_rc, rest_r, color_with_alpha(rest_c, 0.48f), 1.3f);
                }

                alg_canvas_push_scale(canvas, sc, sc, cx, cy);
                const alg_rect sw_rc{cx - base_r, cy - base_r, base_r * 2.0f, base_r * 2.0f};
                alg_canvas_fill_ellipse(canvas, &sw_rc, sw_clr);
                draw_swatch_contrast_rim(canvas, sw_rc, base_r, sw_clr, dark_pop);
                if (chosen) {
                    const float dot_r = 2.7f;
                    const alg_rect inner{cx - dot_r, cy - dot_r, dot_r * 2.0f, dot_r * 2.0f};
                    alg_canvas_fill_ellipse(canvas, &inner, swatch_center_dot_color(sw_clr));
                }
                alg_canvas_pop_scale(canvas);
            }

            // 绘制选中环。
            const float r_alpha = clamp_float(cs->ring_alpha.value, 0.0f, 1.0f);
            if (r_alpha > 0.02f) {
                const int32_t cidx = (active_ring >= 0) ? active_ring : cs->ring_color_idx;
                const alg_color base_sw = (cidx >= 0 && cidx < 32)
                    ? rgb_to_alg_color(kClassicColors[cidx].rgb)
                    : cs->accent;
                const alg_color ring_c = color_with_alpha(
                    swatch_ring_color(base_sw, cs->accent, dark_pop), r_alpha);
                const float rx = body.x + cs->ring_x.value;
                const float ry = body.y + cs->ring_y.value;
                const float rsc = clamp_float(cs->ring_scale.value, 0.84f, 1.24f);
                const float ring_r = 12.0f;
                alg_canvas_push_scale(canvas, rsc, rsc, rx, ry);
                const alg_rect ring_rc{rx - ring_r, ry - ring_r, ring_r * 2.0f, ring_r * 2.0f};
                alg_canvas_stroke_round_rect(canvas, &ring_rc, ring_r, ring_c, 2.0f);
                alg_canvas_pop_scale(canvas);
            }

            draw_modern_pill(kClrCustomIdx, kColorOtherDots);
            return 1;
        }

        case ALG_WE_POINTER_MOVE: {
            if (info == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const int32_t hit = color_popup_hit(*cs, body, info->x, info->y);
            if (hit != cs->hover) {
                cs->hover = hit;
                if (cs->modern) {
                    color_popup_sync_springs(*cs, body, false);
                    alg_widget_request_frame(self, 16.0f);
                }
                alg_widget_invalidate(self);
            }
            return 1;
        }

        case ALG_WE_POINTER_LEAVE:
            if (cs->hover != kClrInvalidIdx) {
                cs->hover = kClrInvalidIdx;
                if (cs->modern) {
                    color_popup_sync_springs(*cs, alg_widget_get_bounds(self), false);
                    alg_widget_request_frame(self, 16.0f);
                }
                alg_widget_invalidate(self);
            }
            return 1;

        case ALG_WE_POINTER_DOWN: {
            if (info == nullptr) return 0;
            const alg_rect body = alg_widget_get_bounds(self);
            const int32_t hit = color_popup_hit(*cs, body, info->x, info->y);
            if (hit != kClrInvalidIdx) color_popup_commit(self, *cs, hit);
            return 1;
        }

        case ALG_WE_KEY_DOWN: {
            if (info == nullptr) return 0;
            if (info->key == ALG_KEY_ESCAPE) {
                if (auto* gs = prop_of(cs->grid)) prop_close_popup(*gs);
                return 1;
            }
            if (info->key == ALG_KEY_ENTER || info->key == ALG_KEY_SPACE) {
                const int32_t target = cs->hover != kClrInvalidIdx ? cs->hover : cs->chosen;
                if (target != kClrInvalidIdx) color_popup_commit(self, *cs, target);
                return 1;
            }
            if (cs->modern) {
                const int32_t cols = kModernClrCols;
                int32_t cur = (cs->hover >= 0 && cs->hover < 32)
                    ? cs->hover
                    : ((cs->chosen >= 0 && cs->chosen < 32) ? cs->chosen : -1);
                int32_t next = cur;
                switch (info->key) {
                    case ALG_KEY_LEFT:  next = (cur < 0) ? 0 : std::max(0, cur - 1); break;
                    case ALG_KEY_RIGHT: next = (cur < 0) ? 0 : std::min(31, cur + 1); break;
                    case ALG_KEY_UP:    next = (cur < 0) ? 0 : std::max(0, cur - cols); break;
                    case ALG_KEY_DOWN:  next = (cur < 0) ? 0 : std::min(31, cur + cols); break;
                    default: return 0;
                }
                if (next != cs->hover) {
                    cs->hover = next;
                    color_popup_sync_springs(*cs, alg_widget_get_bounds(self), false);
                    alg_widget_request_frame(self, 16.0f);
                    alg_widget_invalidate(self);
                }
                return 1;
            }
            return 0;
        }

        default:
            return 0;
    }
}

void prop_ensure_color_popup_class(alg_engine engine) {
    if (engine == 0) return;
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = kColorPopupClass;
    cls.user_data_size = sizeof(ColorPopupState);
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_HAND;
    cls.proc = &color_popup_proc;
    cls.user = nullptr;
    (void)alg_widget_class_register(engine, &cls);
}

void prop_list_popup_commit(alg_widget grid, int32_t id) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    const int32_t row = s->popup_row;
    if (row < 0 || row >= static_cast<int32_t>(s->rows.size())) {
        prop_close_popup(*s);
        return;
    }
    PropRow& r = s->rows[static_cast<size_t>(row)];
    std::string chosen;
    if (r.kind == ALGUI_PROP_BOOL) {
        chosen = (id == 0) ? "真" : "假";
    } else if (id >= 0 && id < static_cast<int32_t>(r.options.size())) {
        chosen = r.options[static_cast<size_t>(id)];
    }
    prop_close_popup(*s);
    if (!chosen.empty() && chosen != r.value) {
        r.value = chosen;
        if (s->on_change != nullptr) {
            s->on_change(grid, row, r.value.c_str(), r.color_argb, s->change_user);
        }
    }
    alg_widget_set_focus(grid);
    alg_widget_invalidate(grid);
}

// 打开下拉列表 / 颜色弹层 / 省略号回调
void ALG_CALL prop_list_popup_select(alg_widget list, int32_t id, void* user) {
    if (alg_widget_get_state(list) != ALG_STATE_PRESSED) return;
    prop_list_popup_commit(alg_widget_from_user(user), id);
}

void ALG_CALL prop_list_popup_activate(alg_widget /*list*/, int32_t id, void* user) {
    prop_list_popup_commit(alg_widget_from_user(user), id);
}

int32_t prop_open_popup_internal(alg_widget self, PropGridState& s, int32_t row) {
    if (row < 0 || row >= static_cast<int32_t>(s.rows.size())) return 0;
    const PropRow& r = s.rows[static_cast<size_t>(row)];
    if (r.kind == ALGUI_PROP_CATEGORY) {
        prop_toggle_category(self, s, row);
        return 1;
    }
    if ((r.flags & ALGUI_PROP_FLAG_READ_ONLY) != 0u) return 0;

    if (r.kind == ALGUI_PROP_ELLIPSIS || r.kind == ALGUI_PROP_TEXT_ELLIPSIS) {
        if (s.on_action != nullptr) {
            s.on_action(self, row, s.action_user);
            return 1;
        }
        return 0;
    }

    prop_close_popup(s);
    if (s.edit_row >= 0) prop_commit_edit_internal(self, s, false);

    const PropGeo g = prop_layout(self, s);
    const int32_t vpos = prop_find_visible_pos(g.vis, row);
    if (vpos < 0) return 0;
    const float row_y = g.grid.y + static_cast<float>(vpos - s.scroll_row) * g.pitch;
    alg_window win = alg_widget_window(self);
    alg_widget root = win != 0 ? alg_window_root(win) : 0;
    const alg_rect root_r = root != 0 ? alg_widget_get_bounds(root) : alg_rect{0.0f, 0.0f, 1024.0f, 768.0f};
    const alg_size win_sz{root_r.w, root_r.h};
    const float grid_font_sz = style_num(self, ALG_STYLE_FONT_SIZE, 12.0f);
    const char* grid_font_fam = alg_widget_style_string(self, ALG_STYLE_FONT_FAMILY, "", ALG_STYLE_ANY_STATE);
    const bool modern = prop_border_style(self) != 0;

    const alg_color cell_bg = style_color(self, ALGUI_STYLE_PROP_CELL_BG, kClassicCellBg);
    const alg_color line_c  = style_color(self, ALGUI_STYLE_PROP_LINE_COLOR, kClassicLine);
    const alg_color val_fg  = style_color(self, ALGUI_STYLE_PROP_VALUE_COLOR, kClassicValue);
    const alg_color sel_bg  = style_color(self, ALGUI_STYLE_PROP_SEL_BG, kClassicSelBg);
    const alg_color btn_bg  = style_color(self, ALGUI_STYLE_PROP_BTN_BG, kClassicBtnBg);
    const alg_color pop_bg  = style_color(self, ALGUI_STYLE_PROP_POPUP_BG, cell_bg);
    const alg_color pop_bd  = style_color(self, ALGUI_STYLE_PROP_POPUP_BORDER, line_c);
    const alg_color accent  = style_color(self, ALGUI_STYLE_PROP_ACCENT, kModernAccentDef);

    if (r.kind == ALGUI_PROP_COLOR) {
        prop_ensure_color_popup_class(alg_widget_engine(self));
        const bool allow_def = (r.flags & ALGUI_PROP_FLAG_COLOR_ALLOW_DEFAULT) != 0u;
        const bool transp    = (r.flags & ALGUI_PROP_FLAG_COLOR_TRANSPARENT) != 0u;
        float pw = 0.0f, ph = 0.0f;
        if (!modern) {
            pw = static_cast<float>(kClassicClrCols) * kClassicClrBox + kClassicClrMargin * 2.0f;
            ph = static_cast<float>(kClassicClrRows) * kClassicClrBox + kClassicClrStripH + kClassicClrMargin * 3.0f
               + (allow_def ? (kClassicClrStripH + kClassicClrMargin) : 0.0f);
        } else {
            const float grid_w = static_cast<float>(kModernClrCols) * kModernClrTile
                               + static_cast<float>(kModernClrCols - 1) * kModernClrGap;
            const float grid_h = static_cast<float>(kModernClrRows) * kModernClrTile
                               + static_cast<float>(kModernClrRows - 1) * kModernClrGap;
            pw = grid_w + kModernClrPad * 2.0f;
            ph = kModernClrPad * 2.0f + kModernClrHeaderH + 8.0f
               + (allow_def ? (kModernClrStripH + 8.0f) : 0.0f)
               + grid_h + 10.0f + kModernClrStripH;
        }
        float px = modern ? (g.grid.x + g.grid.w - pw) : (g.grid.x + g.gutter_w + g.name_col);
        float py = row_y + g.pitch + (modern ? 2.0f : 0.0f);
        if (px + pw > win_sz.w - 6.0f) px = std::max(6.0f, win_sz.w - pw - 6.0f);
        if (px < 6.0f) px = 6.0f;
        if (py + ph > win_sz.h - 6.0f) py = std::max(6.0f, row_y - ph - 2.0f);

        alg_popup_desc desc{};
        desc.struct_size = sizeof(desc);
        desc.owner = self;
        desc.x = px;
        desc.y = py;
        desc.w = pw;
        desc.h = ph;
        desc.close_on_outside = 1;
        alg_widget panel = algui_popup_open(&desc);
        if (panel == 0) return 0;
        alg_widget_set_style_color_all(panel, ALGUI_STYLE_POPUP_BG, modern ? pop_bg : alg_color{0, 0, 0, 0});
        alg_widget_set_style_color_all(panel, ALGUI_STYLE_POPUP_BORDER, modern ? pop_bd : alg_color{0, 0, 0, 0});
        alg_widget_set_style_number(panel, ALGUI_STYLE_POPUP_RADIUS, modern ? 10.0f : 0.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(panel, ALGUI_STYLE_POPUP_PAD, 0.0f, ALG_STYLE_ANY_STATE);

        const alg_rect child_r{px, py, pw, ph};
        alg_widget cp = alg_widget_create_ex(panel, kColorPopupClass, &child_r);
        if (cp == 0) {
            algui_popup_close(panel);
            return 0;
        }
        alg_widget_set_font_size(cp, grid_font_sz);
        if (grid_font_fam != nullptr && grid_font_fam[0] != '\0') alg_widget_set_font_family(cp, grid_font_fam);
        if (auto* cs = color_popup_of(cp)) {
            cs->grid = self;
            cs->row  = row;
            cs->modern = modern;
            cs->allow_default = allow_def;
            cs->transparent_default = transp;
            cs->initial_color = r.color_argb;
            cs->bg = pop_bg;
            cs->border = pop_bd;
            cs->text = val_fg;
            cs->muted = style_color(self, ALGUI_STYLE_PROP_DISABLED_COLOR, kClassicDisabled);
            cs->pill_bg = btn_bg;
            const bool dark_pop = algui::extras::color_luma(pop_bg) < 120;
            cs->pill_hover = dark_pop
                ? alg_color{static_cast<uint8_t>(std::min(255, static_cast<int>(btn_bg.r) + 18)),
                            static_cast<uint8_t>(std::min(255, static_cast<int>(btn_bg.g) + 18)),
                            static_cast<uint8_t>(std::min(255, static_cast<int>(btn_bg.b) + 22)), 255}
                : alg_color{static_cast<uint8_t>(std::max(0, static_cast<int>(btn_bg.r) - 14)),
                            static_cast<uint8_t>(std::max(0, static_cast<int>(btn_bg.g) - 14)),
                            static_cast<uint8_t>(std::max(0, static_cast<int>(btn_bg.b) - 10)), 255};
            cs->accent = accent;
            cs->chosen = kClrInvalidIdx;
            if (r.color_argb == ALGUI_PROP_COLOR_DEFAULT && allow_def) {
                cs->chosen = kClrDefaultIdx;
            } else if (r.color_argb != ALGUI_PROP_COLOR_UNSET && r.color_argb != ALGUI_PROP_COLOR_DEFAULT) {
                const uint32_t rgb = r.color_argb & 0x00FFFFFFu;
                for (int32_t i = 0; i < 32; ++i) {
                    if (kClassicColors[i].rgb == rgb) {
                        cs->chosen = i;
                        break;
                    }
                }
            }
            if (modern) {
                color_popup_sync_springs(*cs, child_r, true);
            }
        }
        s.popup_panel = panel;
        s.popup_child = cp;
        s.popup_row   = row;
        s.popup_kind  = 2;
        return 1;
    }

    if (r.kind == ALGUI_PROP_BOOL || r.kind == ALGUI_PROP_ENUM) {
        std::vector<std::string> items;
        if (r.kind == ALGUI_PROP_BOOL) {
            items.emplace_back("真");
            items.emplace_back("假");
        } else {
            items = r.options;
        }
        if (items.empty()) return 0;

        const float item_h = modern ? 24.0f : std::max(18.0f, g.pitch + 1.0f);
        const float pad    = modern ? 3.0f : 1.0f;
        const float pw = std::max(modern ? 112.0f : 88.0f, g.grid.w - g.gutter_w - g.name_col);
        const float ph = std::min(200.0f, static_cast<float>(items.size()) * item_h + pad * 2.0f + 2.0f);
        float px = g.grid.x + g.gutter_w + g.name_col;
        float py = row_y + g.pitch + (modern ? 2.0f : 0.0f);
        if (px + pw > win_sz.w - 6.0f) px = std::max(6.0f, win_sz.w - pw - 6.0f);
        if (py + ph > win_sz.h - 6.0f) py = std::max(6.0f, row_y - ph - 2.0f);

        alg_popup_desc desc{};
        desc.struct_size = sizeof(desc);
        desc.owner = self;
        desc.x = px;
        desc.y = py;
        desc.w = pw;
        desc.h = ph;
        desc.close_on_outside = 1;
        alg_widget panel = algui_popup_open(&desc);
        if (panel == 0) return 0;

        alg_widget_set_style_color_all(panel, ALGUI_STYLE_POPUP_BG, modern ? pop_bg : cell_bg);
        alg_widget_set_style_color_all(panel, ALGUI_STYLE_POPUP_BORDER, modern ? pop_bd : line_c);
        alg_widget_set_style_number(panel, ALGUI_STYLE_POPUP_RADIUS, modern ? 6.0f : 0.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(panel, ALGUI_STYLE_POPUP_PAD, pad, ALG_STYLE_ANY_STATE);

        const alg_rect lr{px + pad, py + pad, pw - pad * 2.0f, ph - pad * 2.0f};
        alg_widget list = alg_widget_create_ex(panel, ALGUI_CLASS_LIST_VIEW, &lr);
        if (list == 0) {
            algui_popup_close(panel);
            return 0;
        }
        const float widths[1] = {lr.w};
        const char* titles[1] = {""};
        algui_list_view_set_columns(list, widths, titles, 1);
        alg_widget_set_style_number(list, ALGUI_STYLE_LIST_HEADER_HEIGHT, 0.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(list, ALGUI_STYLE_LIST_ROW_HEIGHT, item_h, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(list, ALGUI_STYLE_LIST_CELL_PAD, modern ? 8.0f : 5.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color_all(list, ALG_STYLE_BACKGROUND, alg_color{0, 0, 0, 0});
        alg_widget_set_style_color_all(list, ALG_STYLE_TEXT_COLOR, val_fg);
        alg_widget_set_style_color_all(list, ALGUI_STYLE_LIST_HOVER_COLOR,
                                       modern ? btn_bg : alg_color{sel_bg.r, sel_bg.g, sel_bg.b, 55});
        alg_widget_set_style_color_all(list, ALGUI_STYLE_LIST_SELECT_COLOR,
                                       modern ? sel_bg : alg_color{sel_bg.r, sel_bg.g, sel_bg.b, 95});
        alg_widget_set_font_size(list, grid_font_sz);
        if (grid_font_fam != nullptr && grid_font_fam[0] != '\0') alg_widget_set_font_family(list, grid_font_fam);

        int32_t cur_idx = -1;
        for (int32_t i = 0; i < static_cast<int32_t>(items.size()); ++i) {
            const char* one[1] = {items[static_cast<size_t>(i)].c_str()};
            algui_list_view_add_row(list, one, 1);
            if (items[static_cast<size_t>(i)] == r.value) cur_idx = i;
        }
        if (cur_idx >= 0) algui_list_view_set_selected(list, cur_idx);
        algui_list_view_on_select(list, &prop_list_popup_select, alg_widget_to_user(self));
        algui_list_view_on_activate(list, &prop_list_popup_activate, alg_widget_to_user(self));

        s.popup_panel = panel;
        s.popup_child = list;
        s.popup_row   = row;
        s.popup_kind  = 1;
        return 1;
    }

    return 0;
}

// 绘制下拉、更多和展开图标。
void draw_classic_arrow_7x4(alg_canvas* canvas, const alg_rect& btn, alg_color fg) {
    const float ox = btn.x + std::floor((btn.w - 7.0f) * 0.5f);
    const float oy = btn.y + std::floor((btn.h - 4.0f) * 0.5f);
    for (int32_t row = 0; row < 4; ++row) {
        const float w = static_cast<float>(7 - row * 2);
        const alg_rect r{ox + static_cast<float>(row), oy + static_cast<float>(row), w, 1.0f};
        alg_canvas_fill_rect(canvas, &r, fg);
    }
}

void draw_classic_dots_8x2(alg_canvas* canvas, const alg_rect& btn, alg_color fg) {
    const float ox = btn.x + std::floor((btn.w - 8.0f) * 0.5f);
    const float oy = btn.y + std::floor((btn.h - 2.0f) * 0.5f);
    for (int32_t k = 0; k < 3; ++k) {
        const alg_rect dot{ox + static_cast<float>(k * 3), oy, 2.0f, 2.0f};
        alg_canvas_fill_rect(canvas, &dot, fg);
    }
}

void draw_modern_chevron_down(alg_canvas* canvas, const alg_rect& btn, alg_color fg) {
    // 复用抗锯齿下拉箭头。
    draw_fluent_chevron(canvas, btn.x + btn.w * 0.5f, btn.y + btn.h * 0.5f, 3, 4.0f, 1.35f, fg);
}

void draw_modern_dots(alg_canvas* canvas, const alg_rect& btn, alg_color fg) {
    const float cx = btn.x + btn.w * 0.5f;
    const float cy = btn.y + btn.h * 0.5f;
    for (int32_t k = -1; k <= 1; ++k) {
        const alg_rect d{cx + static_cast<float>(k) * 3.8f - 1.1f, cy - 1.1f, 2.2f, 2.2f};
        alg_canvas_fill_round_rect(canvas, &d, 1.1f, fg);
    }
}

void draw_category_toggle_box(alg_canvas* canvas, float gx, float top, float pitch,
                              bool collapsed, alg_color fg) {
    const float sz = 9.0f;
    const float bx = gx + std::floor((kGutterW - sz) * 0.5f);
    const float by = top + std::floor((pitch - 1.0f - sz) * 0.5f);
    draw_1px_box(canvas, alg_rect{bx, by, sz, sz}, alg_color{fg.r, fg.g, fg.b, 190});
    const alg_rect hbar{bx + 2.0f, by + 4.0f, 5.0f, 1.0f};
    alg_canvas_fill_rect(canvas, &hbar, fg);
    if (collapsed) {
        const alg_rect vbar{bx + 4.0f, by + 2.0f, 1.0f, 5.0f};
        alg_canvas_fill_rect(canvas, &vbar, fg);
    }
}

void draw_classic_sunken_frame(alg_canvas* canvas, const alg_rect& b) {
    draw_3d_rect(canvas, b, alg_color{100, 100, 100, 255}, alg_color{100, 100, 100, 255});
    draw_3d_rect(canvas, alg_rect{b.x + 1.0f, b.y + 1.0f, b.w - 2.0f, b.h - 2.0f},
                 alg_color{160, 160, 160, 255}, alg_color{255, 255, 255, 255});
    draw_3d_rect(canvas, alg_rect{b.x + 2.0f, b.y + 2.0f, b.w - 4.0f, b.h - 4.0f},
                 alg_color{105, 105, 105, 255}, alg_color{227, 227, 227, 255});
}

// 控件过程
int32_t ALG_CALL prop_grid_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                       void* /*user*/) {
    if (event == ALG_WE_INIT) {
        void* raw = alg_widget_user_data(self);
        if (raw == nullptr) return 0;
        auto* s = new (raw) PropGridState();
        s->magic = kPropGridMagic;
        alg_widget_set_font_size(self, 12.0f);
        return 1;
    }
    PropGridState* s = prop_of(self);
    if (s == nullptr) return 0;

    switch (event) {
        case ALG_WE_DESTROY:
            prop_close_popup(*s);
            s->~PropGridState();
            return 1;

        case ALG_WE_PAINT: {
            if (info == nullptr || info->canvas == nullptr) return 0;
            alg_canvas* canvas = info->canvas;
            const PropGeo g = prop_layout(self, *s);

            const alg_color bg_c      = style_color(self, ALGUI_STYLE_PROP_BG, kClassicBg);
            const alg_color cell_c    = style_color(self, ALGUI_STYLE_PROP_CELL_BG, kClassicCellBg);
            const alg_color line_c    = style_color(self, ALGUI_STYLE_PROP_LINE_COLOR, kClassicLine);
            const alg_color text_c    = style_color(self, ALGUI_STYLE_PROP_TEXT_COLOR, kClassicText);
            const alg_color value_c   = style_color(self, ALGUI_STYLE_PROP_VALUE_COLOR, kClassicValue);
            const alg_color sel_bg    = style_color(self, ALGUI_STYLE_PROP_SEL_BG, kClassicSelBg);
            const alg_color sel_fg    = style_color(self, ALGUI_STYLE_PROP_SEL_TEXT, kClassicSelText);
            const alg_color dim_c     = style_color(self, ALGUI_STYLE_PROP_DISABLED_COLOR, kClassicDisabled);
            const alg_color sb_bg     = style_color(self, ALGUI_STYLE_PROP_SCROLL_BG, kClassicScrollBg);
            const alg_color sb_thumb  = style_color(self, ALGUI_STYLE_PROP_SCROLL_THUMB, kClassicScrollThumb);
            const alg_color btn_bg    = style_color(self, ALGUI_STYLE_PROP_BTN_BG, kClassicBtnBg);
            const alg_color btn_fg    = style_color(self, ALGUI_STYLE_PROP_BTN_FG, kClassicBtnFg);
            const alg_color gutter_c  = style_color(self, ALGUI_STYLE_PROP_GUTTER_BG, bg_c);
            const alg_color cat_bg    = style_color(self, ALGUI_STYLE_PROP_CATEGORY_BG, gutter_c);
            const alg_color cat_fg    = style_color(self, ALGUI_STYLE_PROP_CATEGORY_FG, text_c);
            const alg_color accent_c  = style_color(self, ALGUI_STYLE_PROP_ACCENT, kModernAccentDef);
            const int32_t bstyle      = prop_border_style(self);
            const bool modern         = (bstyle != 0);
            const bool dark_grid      = algui::extras::is_dark_surface(cell_c);

            // 1) 外框
            alg_canvas_fill_rect(canvas, &g.body, modern ? cell_c : bg_c);
            if (!modern) draw_classic_sunken_frame(canvas, g.body);
            else draw_1px_box(canvas, g.body, line_c);

            // 2) 空态
            alg_canvas_push_clip_rect(canvas, &g.inner);
            if (g.vis.empty()) {
                const alg_rect empty_r{g.grid.x + 3.0f, g.grid.y + 3.0f,
                                       std::max(0.0f, g.grid.w - 6.0f), g.pitch};
                alg_canvas_draw_text(canvas, self, s->empty_text.c_str(), &empty_r,
                                     text_c, ALG_ALIGN_LEFT, ALG_VALIGN_TOP);
                alg_canvas_pop_clip(canvas);
                return 1;
            }

            // 3) 行下空白填值列底色；左折叠槽铺底；名称列铺底；纵向分列线
            const int32_t total = static_cast<int32_t>(g.vis.size());
            const float content_bottom = std::min(
                g.grid.y + g.grid.h,
                g.grid.y + static_cast<float>(total - s->scroll_row) * g.pitch);
            if (content_bottom < g.grid.y + g.grid.h) {
                const alg_rect below{g.grid.x, content_bottom, g.grid.w,
                                     g.grid.y + g.grid.h - content_bottom};
                alg_canvas_fill_rect(canvas, &below, cell_c);
            }
            if (g.gutter_w > 0.0f) {
                const alg_rect full_gutter{g.grid.x, g.grid.y, g.gutter_w, g.grid.h};
                alg_canvas_fill_rect(canvas, &full_gutter, gutter_c);
            }

            const float name_x = g.grid.x + g.gutter_w;
            const alg_rect name_col_bg{name_x, g.grid.y, g.name_col,
                                       std::max(0.0f, content_bottom - g.grid.y)};
            alg_canvas_fill_rect(canvas, &name_col_bg, bg_c);
            const alg_rect vsep{name_x + g.name_col, g.grid.y, 1.0f,
                                std::max(0.0f, content_bottom - g.grid.y)};
            alg_canvas_fill_rect(canvas, &vsep, line_c);

            // 4) 逐可见行绘制
            const float val_x_base = name_x + g.name_col + 1.0f;
            const float val_w_base = std::max(0.0f, g.grid.w - g.gutter_w - g.name_col - 1.0f);
            for (int32_t vi = s->scroll_row; vi < total; ++vi) {
                const float top = g.grid.y + static_cast<float>(vi - s->scroll_row) * g.pitch;
                if (top >= g.grid.y + g.grid.h) break;
                const float row_h = g.pitch - 1.0f;
                const float sep_y = top + row_h;
                const int32_t row_idx = g.vis[static_cast<size_t>(vi)];
                const PropRow& row = s->rows[static_cast<size_t>(row_idx)];
                const bool selected = (row_idx == s->selected);

                if (row.kind == ALGUI_PROP_CATEGORY) {
                    // 分组标题行包括底色、展开按钮和组名。
                    const alg_rect cat_r{g.grid.x, top, g.grid.w, g.pitch};
                    alg_canvas_fill_rect(canvas, &cat_r, selected ? alg_color{sel_bg.r, sel_bg.g, sel_bg.b, 85} : cat_bg);
                    const bool is_col = (row.flags & ALGUI_PROP_FLAG_COLLAPSED) != 0u;
                    draw_category_toggle_box(canvas, g.grid.x, top, g.pitch, is_col, cat_fg);
                    const alg_rect title_r{name_x + 4.0f, top, std::max(0.0f, g.grid.w - g.gutter_w - 8.0f), row_h};
                    alg_canvas_push_clip_rect(canvas, &cat_r);
                    alg_canvas_draw_text_weighted(canvas, self, row.name.c_str(), &title_r,
                                                  cat_fg, ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE, 600);
                    alg_canvas_pop_clip(canvas);
                    continue;
                }

                // 左侧折叠槽（保持干净底色，不被紫色选中态侵入）
                if (g.gutter_w > 0.0f) {
                    const alg_rect gcell{g.grid.x, top, g.gutter_w, g.pitch};
                    alg_canvas_fill_rect(canvas, &gcell, gutter_c);
                }

                // 名称格
                const alg_rect name_cell{name_x, top, g.name_col, row_h};
                alg_canvas_fill_rect(canvas, &name_cell, selected ? sel_bg : bg_c);
                const alg_color name_fg = selected
                    ? sel_fg
                    : ((row.flags & ALGUI_PROP_FLAG_DISABLED_SUB) != 0u ? dim_c : text_c);
                const float pad_l = modern ? 5.0f : 2.0f;
                const std::string disp_name = prop_display_name(row);
                const alg_rect name_txt{name_x + pad_l, top,
                                        std::max(0.0f, g.name_col - pad_l - 2.0f), row_h};
                alg_canvas_push_clip_rect(canvas, &name_cell);
                alg_canvas_draw_text(canvas, self, disp_name.c_str(), &name_txt,
                                     name_fg, ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                alg_canvas_pop_clip(canvas);

                // 纵向分隔线（该行段）
                const alg_rect row_vsep{name_x + g.name_col, top, 1.0f, g.pitch};
                alg_canvas_fill_rect(canvas, &row_vsep, line_c);

                // 值格
                const bool hovered = modern && (row_idx == s->hover_row);
                const alg_rect val_cell{val_x_base, top, val_w_base, row_h};
                alg_canvas_fill_rect(canvas, &val_cell, cell_c);
                if (hovered && !selected) {
                    const alg_color wash = dark_grid
                        ? alg_color{255, 255, 255, 10}
                        : color_with_alpha(accent_c, 0.055f);
                    alg_canvas_fill_rect(canvas, &val_cell, wash);
                }

                const bool has_btn = selected && (row.flags & ALGUI_PROP_FLAG_READ_ONLY) == 0u
                                     && prop_button_kind(row.kind) != 0;
                const float val_clip_w = std::max(0.0f, val_w_base - (has_btn ? g.pitch : 0.0f));
                const alg_rect val_clip{val_x_base, top, val_clip_w, row_h};
                const alg_color val_draw_fg = (row.flags & ALGUI_PROP_FLAG_DISABLED_SUB) != 0u ? dim_c : value_c;

                if (row_idx != s->edit_row) {
                    alg_canvas_push_clip_rect(canvas, &val_clip);
                    const float vx = name_x + g.name_col + (modern ? 6.0f : 4.0f);
                    if (row.kind == ALGUI_PROP_COLOR) {
                        const bool transp = (row.flags & ALGUI_PROP_FLAG_COLOR_TRANSPARENT) != 0u;
                        const bool special = (row.color_argb == ALGUI_PROP_COLOR_DEFAULT
                                              || row.color_argb == ALGUI_PROP_COLOR_UNSET);
                        const char* lbl = row.value.empty()
                            ? classic_color_name(row.color_argb, transp)
                            : row.value.c_str();
                        if (special && !modern) {
                            const alg_rect tr{vx, top, std::max(0.0f, val_clip.x + val_clip.w - vx), row_h};
                            alg_canvas_draw_text(canvas, self, lbl, &tr, val_draw_fg,
                                                 ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                        } else if (modern) {
                            const float row_cy = top + row_h * 0.5f;
                            const float dot_r = std::min(5.8f, std::max(4.4f, (row_h - 8.0f) * 0.5f));
                            const float dot_cx = vx + dot_r + 2.0f;
                            const alg_rect dot_rc{dot_cx - dot_r, row_cy - dot_r, dot_r * 2.0f, dot_r * 2.0f};
                            const float ring_r = dot_r + 2.0f;
                            const alg_rect ring_rc{dot_cx - ring_r, row_cy - ring_r, ring_r * 2.0f, ring_r * 2.0f};
                            if (special) {
                                alg_canvas_fill_ellipse(canvas, &dot_rc, btn_bg);
                                alg_canvas_stroke_round_rect(canvas, &dot_rc, dot_r,
                                                             (selected || hovered) ? accent_c : line_c, 1.1f);
                                const float tx = dot_cx + dot_r + 7.0f;
                                const alg_rect tr{tx, top, std::max(0.0f, val_clip.x + val_clip.w - tx), row_h};
                                alg_canvas_draw_text(canvas, self, lbl, &tr, val_draw_fg,
                                                     ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                            } else {
                                const alg_color sw_clr = rgb_to_alg_color(row.color_argb);
                                if (selected || hovered) {
                                    const alg_color rc = swatch_ring_color(sw_clr, accent_c, dark_grid);
                                    alg_canvas_stroke_round_rect(canvas, &ring_rc, ring_r,
                                                                 color_with_alpha(rc, 0.90f), 1.4f);
                                } else {
                                    alg_canvas_stroke_round_rect(canvas, &ring_rc, ring_r,
                                                                 color_with_alpha(line_c, dark_grid ? 0.50f : 0.62f), 1.0f);
                                }
                                alg_canvas_fill_ellipse(canvas, &dot_rc, sw_clr);
                                draw_swatch_contrast_rim(canvas, dot_rc, dot_r, sw_clr, dark_grid);

                                const float tx = dot_cx + dot_r + 7.0f;
                                const float right_edge = val_clip.x + val_clip.w;
                                const float avail_w = right_edge - tx;
                                float name_right = right_edge;
                                if (avail_w >= 116.0f) {
                                    char hex_tag[12];
                                    std::snprintf(hex_tag, sizeof(hex_tag), "#%06X",
                                                  static_cast<unsigned>(row.color_argb & 0x00FFFFFFu));
                                    const float tag_w = 56.0f;
                                    const float tag_h = std::min(16.0f, std::max(13.0f, row_h - 4.0f));
                                    const alg_rect tag_rc{right_edge - tag_w - 4.0f,
                                                          row_cy - tag_h * 0.5f, tag_w, tag_h};
                                    const alg_color pill_tint = swatch_pill_tint_color(sw_clr, dim_c, dark_grid);
                                    const alg_color pill_txt = swatch_pill_text_color(sw_clr, dark_grid);
                                    alg_canvas_fill_round_rect(canvas, &tag_rc, tag_h * 0.5f,
                                                               color_with_alpha(pill_tint, dark_grid ? 0.20f : 0.12f));
                                    alg_canvas_stroke_round_rect(canvas, &tag_rc, tag_h * 0.5f,
                                                                 color_with_alpha(pill_tint, dark_grid ? 0.52f : 0.45f), 1.0f);
                                    alg_canvas_draw_text_sized(canvas, self, hex_tag, &tag_rc, pill_txt,
                                                               ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE, 9.5f);
                                    name_right = tag_rc.x - 4.0f;
                                }
                                const alg_rect tr{tx, top, std::max(0.0f, name_right - tx), row_h};
                                alg_canvas_draw_text(canvas, self, lbl, &tr, val_draw_fg,
                                                     ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                            }
                        } else {
                            const float sw_h = std::max(6.0f, g.pitch - 5.0f);
                            const alg_rect sw{vx, top + 2.0f, kSwatchW, sw_h};
                            alg_canvas_fill_rect(canvas, &sw, rgb_to_alg_color(row.color_argb));
                            draw_1px_box(canvas, sw, line_c);
                            const float tx = sw.x + sw.w + 3.0f;
                            const alg_rect tr{tx, top, std::max(0.0f, val_clip.x + val_clip.w - tx), row_h};
                            alg_canvas_draw_text(canvas, self, lbl, &tr, value_c,
                                                 ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                        }
                    } else if (!row.value.empty()) {
                        const alg_rect tr{vx, top, std::max(0.0f, val_clip.x + val_clip.w - vx), row_h};
                        alg_canvas_draw_text(canvas, self, row.value.c_str(), &tr, val_draw_fg,
                                             ALG_ALIGN_LEFT, ALG_VALIGN_MIDDLE);
                    }
                    alg_canvas_pop_clip(canvas);
                }

                // 行底分隔横线（含折叠槽时从 name_x 开始，避免切断左侧连续槽）
                const alg_rect hsep{name_x, sep_y, g.grid.w - g.gutter_w, 1.0f};
                alg_canvas_fill_rect(canvas, &hsep, line_c);
                if ((row.flags & ALGUI_PROP_FLAG_GROUP_LINE) != 0u) {
                    const alg_rect gsep{name_x, sep_y - 1.0f, g.grid.w - g.gutter_w, 1.0f};
                    alg_canvas_fill_rect(canvas, &gsep, line_c);
                }
            }

            // 5) 选中行右侧动作按钮
            alg_rect btn{};
            if (s->selected >= 0 && prop_button_rect_window(self, *s, s->selected, btn)) {
                const int32_t bkind = prop_button_kind(s->rows[static_cast<size_t>(s->selected)].kind);
                if (!modern) {
                    alg_canvas_fill_rect(canvas, &btn, btn_bg);
                    draw_3d_rect(canvas, btn, alg_color{255, 255, 255, 255}, alg_color{0, 0, 0, 255});
                    if (bkind == 1) draw_classic_arrow_7x4(canvas, btn, btn_fg);
                    else if (bkind == 2) draw_classic_dots_8x2(canvas, btn, btn_fg);
                } else {
                    const alg_rect mbtn{btn.x + 1.0f, btn.y + 1.0f, btn.w - 2.0f, btn.h - 2.0f};
                    alg_canvas_fill_round_rect(canvas, &mbtn, 3.0f, btn_bg);
                    if (bkind == 1) draw_modern_chevron_down(canvas, mbtn, btn_fg);
                    else if (bkind == 2) draw_modern_dots(canvas, mbtn, btn_fg);
                }
            }

            // 6) 右侧竖向滚动条
            if (g.has_sb) {
                alg_canvas_fill_rect(canvas, &g.sb_track, sb_bg);
                const float rad = std::min(3.0f, g.sb_thumb.w * 0.5f);
                alg_canvas_fill_round_rect(canvas, &g.sb_thumb, rad, sb_thumb);
            }

            alg_canvas_pop_clip(canvas);
            prop_reposition_edit(self, *s);
            return 1;
        }

        case ALG_WE_POINTER_DOWN: {
            if (info == nullptr) return 0;
            const PropGeo g = prop_layout(self, *s);
            const float wx = g.body.x + info->x;
            const float wy = g.body.y + info->y;
            alg_widget_set_focus(self);

            // 命中右侧滚动条
            if (g.has_sb && wx >= g.sb_track.x && wx <= g.sb_track.x + g.sb_track.w
                && wy >= g.sb_track.y && wy <= g.sb_track.y + g.sb_track.h) {
                if (wy >= g.sb_thumb.y && wy <= g.sb_thumb.y + g.sb_thumb.h) {
                    s->sb_dragging = true;
                    s->sb_drag_start_y = wy;
                    s->sb_drag_start_row = s->scroll_row;
                } else if (wy < g.sb_thumb.y) {
                    s->scroll_row = std::max(0, s->scroll_row - kPageRows);
                } else {
                    s->scroll_row = std::min(g.max_scroll, s->scroll_row + kPageRows);
                }
                prop_reposition_edit(self, *s);
                alg_widget_invalidate(self);
                return 1;
            }

            if (g.vis.empty()) return 1;
            const int32_t total = static_cast<int32_t>(g.vis.size());
            int32_t vpos = s->scroll_row + static_cast<int32_t>(std::floor((wy - g.grid.y) / g.pitch));
            if (vpos < 0) vpos = 0;
            if (vpos >= total) vpos = total - 1;
            const int32_t row = g.vis[static_cast<size_t>(vpos)];

            // 分组标题行：点左侧折叠盒立即展开/折叠，点标题选中
            if (s->rows[static_cast<size_t>(row)].kind == ALGUI_PROP_CATEGORY) {
                if (wx < g.grid.x + g.gutter_w + 4.0f) {
                    prop_toggle_category(self, *s, row);
                } else {
                    prop_select_row(self, *s, row, false);
                }
                return 1;
            }

            const bool was_selected = (row == s->selected);
            const bool in_value_col = (wx > g.grid.x + g.gutter_w + g.name_col);
            if (!was_selected) {
                prop_select_row(self, *s, row, false);
                // 点击名称列仅选中行方便浏览说明；直接点击值列则一步展开弹层或进入内联编辑。
                if (!in_value_col || row < 0 || row >= static_cast<int32_t>(s->rows.size())) {
                    return 1;
                }
            }

            alg_rect btn{};
            const bool hit_btn = prop_button_rect_window(self, *s, row, btn)
                                 && wx >= btn.x && wx <= btn.x + btn.w
                                 && wy >= btn.y && wy <= btn.y + btn.h;
            if (in_value_col) {
                const PropRow& r = s->rows[static_cast<size_t>(row)];
                if (hit_btn) {
                    (void)prop_open_popup_internal(self, *s, row);
                } else if (prop_is_inline_editable(r.kind)) {
                    (void)prop_begin_edit_internal(self, *s, row);
                } else if (r.kind == ALGUI_PROP_BOOL || r.kind == ALGUI_PROP_ENUM
                           || r.kind == ALGUI_PROP_COLOR || r.kind == ALGUI_PROP_ELLIPSIS) {
                    (void)prop_open_popup_internal(self, *s, row);
                }
            }
            return 1;
        }

        case ALG_WE_POINTER_DOWN_RIGHT: {
            if (info == nullptr) return 0;
            const PropGeo g = prop_layout(self, *s);
            const float wx = g.body.x + info->x;
            const float wy = g.body.y + info->y;
            int32_t row = -1;
            if (!g.vis.empty() && wx >= g.grid.x && wx <= g.grid.x + g.grid.w
                && wy >= g.grid.y && wy < g.grid.y + g.grid.h) {
                const int32_t total = static_cast<int32_t>(g.vis.size());
                const int32_t vpos = s->scroll_row + static_cast<int32_t>(std::floor((wy - g.grid.y) / g.pitch));
                if (vpos >= 0 && vpos < total) {
                    row = g.vis[static_cast<size_t>(vpos)];
                }
            }
            if (row >= 0 && row != s->selected) {
                prop_select_row(self, *s, row, false);
            }
            alg_widget_set_focus(self);
            if (s->on_context_menu != nullptr) {
                s->opening_context_menu = true;
                const int32_t handled = s->on_context_menu(self, row, wx, wy, s->context_menu_user);
                s->opening_context_menu = false;
                return handled != 0 ? 1 : 0;
            }
            return 0;
        }

        case ALG_WE_POINTER_MOVE: {
            if (info == nullptr) return 0;
            const PropGeo g = prop_layout(self, *s);
            const float wx = g.body.x + info->x;
            const float wy = g.body.y + info->y;
            if (s->sb_dragging && g.has_sb && g.max_scroll > 0) {
                const float usable = std::max(1.0f, g.sb_track.h - 8.0f - g.sb_thumb.h);
                const float dy = wy - s->sb_drag_start_y;
                const int32_t next = s->sb_drag_start_row
                    + static_cast<int32_t>(std::round((dy / usable) * static_cast<float>(g.max_scroll)));
                const int32_t clamped = std::max(0, std::min(g.max_scroll, next));
                if (clamped != s->scroll_row) {
                    s->scroll_row = clamped;
                    prop_reposition_edit(self, *s);
                    alg_widget_invalidate(self);
                }
                return 1;
            }
            const bool over_sb = g.has_sb && wx >= g.sb_track.x && wx <= g.sb_track.x + g.sb_track.w;
            int32_t next_hover = -1;
            if (!over_sb && !g.vis.empty() && wx >= g.grid.x && wx <= g.grid.x + g.grid.w
                && wy >= g.grid.y && wy < g.grid.y + g.grid.h) {
                const int32_t total = static_cast<int32_t>(g.vis.size());
                const int32_t vpos = s->scroll_row + static_cast<int32_t>(std::floor((wy - g.grid.y) / g.pitch));
                if (vpos >= 0 && vpos < total) {
                    next_hover = g.vis[static_cast<size_t>(vpos)];
                }
            }
            if (over_sb != s->sb_hover || next_hover != s->hover_row) {
                s->sb_hover = over_sb;
                s->hover_row = next_hover;
                alg_widget_invalidate(self);
            }
            return 0;
        }

        case ALG_WE_POINTER_UP:
            if (s->sb_dragging) {
                s->sb_dragging = false;
                alg_widget_invalidate(self);
                return 1;
            }
            return 0;

        case ALG_WE_POINTER_LEAVE: {
            bool dirty = false;
            if (s->sb_hover && !s->sb_dragging) {
                s->sb_hover = false;
                dirty = true;
            }
            if (s->hover_row != -1) {
                s->hover_row = -1;
                dirty = true;
            }
            if (dirty) alg_widget_invalidate(self);
            return 0;
        }

        case ALG_WE_DOUBLE_CLICK: {
            if (info == nullptr) return 0;
            const PropGeo g = prop_layout(self, *s);
            if (g.vis.empty()) return 0;
            const float wx = g.body.x + info->x;
            const float wy = g.body.y + info->y;
            const int32_t total = static_cast<int32_t>(g.vis.size());
            const int32_t vpos = s->scroll_row + static_cast<int32_t>(std::floor((wy - g.grid.y) / g.pitch));
            if (vpos < 0 || vpos >= total) return 0;
            const int32_t row = g.vis[static_cast<size_t>(vpos)];
            if (s->rows[static_cast<size_t>(row)].kind == ALGUI_PROP_CATEGORY) {
                prop_toggle_category(self, *s, row);
                return 1;
            }
            prop_select_row(self, *s, row, false);
            PropRow& r = s->rows[static_cast<size_t>(row)];
            if ((r.flags & ALGUI_PROP_FLAG_READ_ONLY) != 0u) return 1;
            if (r.kind == ALGUI_PROP_BOOL && wx > g.grid.x + g.gutter_w + g.name_col) {
                r.value = (r.value == "真") ? "假" : "真";
                if (s->on_change != nullptr) {
                    s->on_change(self, row, r.value.c_str(), r.color_argb, s->change_user);
                }
                alg_widget_invalidate(self);
                return 1;
            }
            if (prop_is_inline_editable(r.kind)) {
                (void)prop_begin_edit_internal(self, *s, row);
            } else {
                (void)prop_open_popup_internal(self, *s, row);
            }
            return 1;
        }

        case ALG_WE_WHEEL: {
            if (info == nullptr) return 0;
            const PropGeo g = prop_layout(self, *s);
            if (g.max_scroll <= 0) return 0;
            const int32_t mult = (info->alt != 0 && info->ctrl == 0) ? 5 : 1;
            const int32_t step = (info->delta > 0.0f ? -3 : 3) * mult;
            const int32_t next = std::max(0, std::min(g.max_scroll, s->scroll_row + step));
            if (next != s->scroll_row) {
                s->scroll_row = next;
                prop_reposition_edit(self, *s);
                alg_widget_invalidate(self);
                return 1;
            }
            return 0;
        }

        case ALG_WE_KEY_DOWN: {
            if (info == nullptr) return 0;
            const PropGeo g = prop_layout(self, *s);
            if (g.vis.empty()) return 0;

            // Shift+F10 / Apps 键触发上下文菜单
            const bool apps_key = (info->key == ALG_KEY_NONE) &&
                                  (info->key_code == 0x5D /*VK_APPS*/ || info->key_code == 0xFF67 /*XK_Menu*/) &&
                                  info->shift == 0 && info->ctrl == 0 && info->alt == 0;
            const bool shift_f10 = (info->key == ALG_KEY_NONE) &&
                                   info->shift != 0 && info->ctrl == 0 && info->alt == 0 &&
                                   (info->key_code == 0x79 /*VK_F10*/ || info->key_code == 0xFFC7 /*XK_F10*/);
            if ((apps_key || shift_f10) && s->on_context_menu != nullptr) {
                alg_rect rr{};
                float ax = g.body.x + g.body.w * 0.5f;
                float ay = g.body.y + g.pitch;
                if (s->selected >= 0 && prop_row_rect_window(self, *s, s->selected, rr)) {
                    ax = rr.x + g.gutter_w + g.name_col + 8.0f;
                    ay = rr.y + rr.h;
                }
                s->opening_context_menu = true;
                const int32_t handled = s->on_context_menu(self, s->selected, ax, ay, s->context_menu_user);
                s->opening_context_menu = false;
                return handled != 0 ? 1 : 0;
            }

            // Ctrl+C：未进入行内编辑时直接复制当前选中属性的值文本
            if (info->ctrl != 0 && info->alt == 0 && info->shift == 0 && s->edit_row < 0 &&
                (info->key_code == 'C' || info->key_code == 'c') &&
                s->selected >= 0 && s->selected < static_cast<int32_t>(s->rows.size())) {
                const PropRow& r = s->rows[static_cast<size_t>(s->selected)];
                if (r.kind != ALGUI_PROP_CATEGORY) {
                    if (alg_window win = alg_widget_window(self)) {
                        const char* copy_txt = (r.kind == ALGUI_PROP_COLOR && r.value.empty())
                            ? classic_color_name(r.color_argb,
                                                 (r.flags & ALGUI_PROP_FLAG_COLOR_TRANSPARENT) != 0u)
                            : r.value.c_str();
                        (void)alg_clipboard_set_text(win, copy_txt);
                        return 1;
                    }
                }
            }

            const int32_t last_v = static_cast<int32_t>(g.vis.size()) - 1;
            int32_t cur_v = prop_find_visible_pos(g.vis, s->selected);
            if (cur_v < 0) cur_v = 0;

            // 分组行支持 ← 折叠 / → 展开
            if (s->selected >= 0 && s->rows[static_cast<size_t>(s->selected)].kind == ALGUI_PROP_CATEGORY) {
                const bool is_col = (s->rows[static_cast<size_t>(s->selected)].flags & ALGUI_PROP_FLAG_COLLAPSED) != 0u;
                if (info->key == ALG_KEY_LEFT && !is_col) {
                    prop_toggle_category(self, *s, s->selected);
                    return 1;
                }
                if (info->key == ALG_KEY_RIGHT && is_col) {
                    prop_toggle_category(self, *s, s->selected);
                    return 1;
                }
            }

            switch (info->key) {
                case ALG_KEY_UP:
                case ALG_KEY_LEFT:
                    prop_select_row(self, *s, g.vis[static_cast<size_t>(std::max(0, cur_v - 1))], true);
                    return 1;
                case ALG_KEY_DOWN:
                case ALG_KEY_RIGHT:
                    prop_select_row(self, *s, g.vis[static_cast<size_t>(std::min(last_v, cur_v + 1))], true);
                    return 1;
                case ALG_KEY_PAGE_UP:
                    prop_select_row(self, *s, g.vis[static_cast<size_t>(std::max(0, cur_v - kPageRows))], true);
                    return 1;
                case ALG_KEY_PAGE_DOWN:
                    prop_select_row(self, *s, g.vis[static_cast<size_t>(std::min(last_v, cur_v + kPageRows))], true);
                    return 1;
                case ALG_KEY_HOME:
                    prop_select_row(self, *s, g.vis[0], true);
                    return 1;
                case ALG_KEY_END:
                    prop_select_row(self, *s, g.vis[static_cast<size_t>(last_v)], true);
                    return 1;
                case ALG_KEY_ENTER:
                case ALG_KEY_SPACE: {
                    if (s->selected < 0) return 0;
                    const PropRow& r = s->rows[static_cast<size_t>(s->selected)];
                    if (r.kind == ALGUI_PROP_CATEGORY) {
                        prop_toggle_category(self, *s, s->selected);
                        return 1;
                    }
                    if (prop_is_inline_editable(r.kind)) {
                        return prop_begin_edit_internal(self, *s, s->selected);
                    }
                    return prop_open_popup_internal(self, *s, s->selected);
                }
                case ALG_KEY_ESCAPE:
                    prop_close_popup(*s);
                    return 1;
                default:
                    return 0;
            }
        }

        case ALG_WE_TEXT_INPUT: {
            if (info == nullptr || info->text_utf8 == nullptr || info->text_utf8[0] == '\0') return 0;
            // 控制字符 0x03（Ctrl+C）：兼容以字符事件送达的测试与平台路径
            if (info->ctrl != 0 && info->alt == 0 && s->edit_row < 0 &&
                static_cast<unsigned char>(info->text_utf8[0]) == 0x03u &&
                s->selected >= 0 && s->selected < static_cast<int32_t>(s->rows.size())) {
                const PropRow& r = s->rows[static_cast<size_t>(s->selected)];
                if (r.kind != ALGUI_PROP_CATEGORY) {
                    if (alg_window win = alg_widget_window(self)) {
                        const char* copy_txt = (r.kind == ALGUI_PROP_COLOR && r.value.empty())
                            ? classic_color_name(r.color_argb,
                                                 (r.flags & ALGUI_PROP_FLAG_COLOR_TRANSPARENT) != 0u)
                            : r.value.c_str();
                        (void)alg_clipboard_set_text(win, copy_txt);
                        return 1;
                    }
                }
            }
            return 0;
        }

        case ALG_WE_FOCUS_IN:
        case ALG_WE_FOCUS_OUT:
            alg_widget_invalidate(self);
            return 1;

        default:
            return 0;
    }
}

} // namespace

// 公开 C ABI 包装（必须在匿名命名空间之外）
extern "C" {

ALG_API alg_widget ALG_CALL algui_prop_grid_create(alg_widget parent, const alg_rect* bounds) {
    if (parent == 0 || bounds == 0) return 0;
    return alg_widget_create_ex(parent, ALGUI_CLASS_PROPERTY_GRID, bounds);
}

ALG_API void ALG_CALL algui_prop_grid_clear(alg_widget grid) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    prop_close_popup(*s);
    prop_hide_edit(*s);
    s->rows.clear();
    s->selected = -1;
    s->hover_row = -1;
    s->scroll_row = 0;
    s->name_w_dirty = true;
    alg_widget_invalidate(grid);
}

ALG_API int32_t ALG_CALL algui_prop_grid_add_row(alg_widget grid, const algui_prop_row_desc* desc) {
    auto* s = prop_of(grid);
    if (s == nullptr || desc == nullptr || desc->struct_size < sizeof(algui_prop_row_desc)) {
        return -1;
    }
    PropRow r{};
    r.name        = desc->name_utf8 != nullptr ? desc->name_utf8 : "";
    r.value       = desc->value_utf8 != nullptr ? desc->value_utf8 : "";
    r.options     = split_options(desc->options_utf8);
    r.description = desc->description_utf8 != nullptr ? desc->description_utf8 : "";
    r.kind        = desc->kind;
    r.flags       = desc->flags;
    r.color_argb  = desc->color_argb;
    r.indent      = desc->indent > 0 ? desc->indent : 0;
    r.user_data   = desc->user_data;
    if (r.kind == ALGUI_PROP_COLOR && r.value.empty()) {
        const bool transp = (r.flags & ALGUI_PROP_FLAG_COLOR_TRANSPARENT) != 0u;
        r.value = classic_color_name(r.color_argb, transp);
    }
    s->rows.push_back(std::move(r));
    s->name_w_dirty = true;
    alg_widget_invalidate(grid);
    return static_cast<int32_t>(s->rows.size()) - 1;
}

ALG_API int32_t ALG_CALL algui_prop_grid_row_count(alg_widget grid) {
    auto* s = prop_of(grid);
    return s != nullptr ? static_cast<int32_t>(s->rows.size()) : 0;
}

ALG_API void ALG_CALL algui_prop_grid_set_value(alg_widget grid, int32_t row,
                                                const char* value_utf8) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) return;
    s->rows[static_cast<size_t>(row)].value = value_utf8 != nullptr ? value_utf8 : "";
    alg_widget_invalidate(grid);
}

ALG_API int32_t ALG_CALL algui_prop_grid_get_value(alg_widget grid, int32_t row,
                                                   char* buf, int32_t cap) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) return 0;
    const std::string& v = s->rows[static_cast<size_t>(row)].value;
    const int32_t n = static_cast<int32_t>(v.size());
    if (buf == nullptr) return n;
    if (cap <= n) return 0;
    if (n > 0) std::memcpy(buf, v.data(), static_cast<size_t>(n));
    buf[n] = '\0';
    return n;
}

ALG_API void ALG_CALL algui_prop_grid_set_color(alg_widget grid, int32_t row, uint32_t color_argb) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) return;
    PropRow& r = s->rows[static_cast<size_t>(row)];
    r.color_argb = color_argb;
    r.value = classic_color_name(color_argb, (r.flags & ALGUI_PROP_FLAG_COLOR_TRANSPARENT) != 0u);
    alg_widget_invalidate(grid);
}

ALG_API uint32_t ALG_CALL algui_prop_grid_get_color(alg_widget grid, int32_t row) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) {
        return ALGUI_PROP_COLOR_UNSET;
    }
    return s->rows[static_cast<size_t>(row)].color_argb;
}

ALG_API void ALG_CALL algui_prop_grid_set_flags(alg_widget grid, int32_t row, uint32_t flags) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) return;
    s->rows[static_cast<size_t>(row)].flags = flags;
    alg_widget_invalidate(grid);
}

ALG_API uint32_t ALG_CALL algui_prop_grid_get_flags(alg_widget grid, int32_t row) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) return 0u;
    return s->rows[static_cast<size_t>(row)].flags;
}

ALG_API void ALG_CALL algui_prop_grid_set_selected(alg_widget grid, int32_t row) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    prop_select_row(grid, *s, row, true);
}

ALG_API int32_t ALG_CALL algui_prop_grid_selected(alg_widget grid) {
    auto* s = prop_of(grid);
    return s != nullptr ? s->selected : -1;
}

ALG_API void ALG_CALL algui_prop_grid_set_scroll_row(alg_widget grid, int32_t first_row) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    const PropGeo g = prop_layout(grid, *s);
    s->scroll_row = std::max(0, std::min(g.max_scroll, first_row));
    prop_reposition_edit(grid, *s);
    alg_widget_invalidate(grid);
}

ALG_API int32_t ALG_CALL algui_prop_grid_scroll_row(alg_widget grid) {
    auto* s = prop_of(grid);
    return s != nullptr ? s->scroll_row : 0;
}

ALG_API void ALG_CALL algui_prop_grid_set_empty_text(alg_widget grid, const char* text_utf8) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    s->empty_text = text_utf8 != nullptr ? text_utf8 : "";
    alg_widget_invalidate(grid);
}

ALG_API const char* ALG_CALL algui_prop_grid_row_name(alg_widget grid, int32_t row) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) return "";
    return s->rows[static_cast<size_t>(row)].name.c_str();
}

ALG_API const char* ALG_CALL algui_prop_grid_row_description(alg_widget grid, int32_t row) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) return "";
    return s->rows[static_cast<size_t>(row)].description.c_str();
}

ALG_API void* ALG_CALL algui_prop_grid_row_user_data(alg_widget grid, int32_t row) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) return nullptr;
    return s->rows[static_cast<size_t>(row)].user_data;
}

ALG_API void ALG_CALL algui_prop_grid_set_category_collapsed(alg_widget grid, int32_t row,
                                                             int32_t collapsed) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) return;
    PropRow& r = s->rows[static_cast<size_t>(row)];
    if (r.kind != ALGUI_PROP_CATEGORY) return;
    const bool cur = (r.flags & ALGUI_PROP_FLAG_COLLAPSED) != 0u;
    const bool want = collapsed != 0;
    if (cur != want) prop_toggle_category(grid, *s, row);
}

ALG_API int32_t ALG_CALL algui_prop_grid_category_collapsed(alg_widget grid, int32_t row) {
    auto* s = prop_of(grid);
    if (s == nullptr || row < 0 || row >= static_cast<int32_t>(s->rows.size())) return 0;
    const PropRow& r = s->rows[static_cast<size_t>(row)];
    return (r.kind == ALGUI_PROP_CATEGORY && (r.flags & ALGUI_PROP_FLAG_COLLAPSED) != 0u) ? 1 : 0;
}

ALG_API int32_t ALG_CALL algui_prop_grid_row_rect(alg_widget grid, int32_t row, alg_rect* out_rect) {
    auto* s = prop_of(grid);
    if (s == nullptr || out_rect == nullptr) return 0;
    return prop_row_rect_window(grid, *s, row, *out_rect) ? 1 : 0;
}

ALG_API int32_t ALG_CALL algui_prop_grid_button_rect(alg_widget grid, int32_t row,
                                                     alg_rect* out_rect) {
    auto* s = prop_of(grid);
    if (s == nullptr || out_rect == nullptr) return 0;
    return prop_button_rect_window(grid, *s, row, *out_rect) ? 1 : 0;
}

ALG_API float ALG_CALL algui_prop_grid_name_column_width(alg_widget grid) {
    auto* s = prop_of(grid);
    if (s == nullptr) return 0.0f;
    return prop_layout(grid, *s).name_col;
}

ALG_API int32_t ALG_CALL algui_prop_grid_begin_edit(alg_widget grid, int32_t row) {
    auto* s = prop_of(grid);
    if (s == nullptr) return 0;
    return prop_begin_edit_internal(grid, *s, row);
}

ALG_API void ALG_CALL algui_prop_grid_commit_edit(alg_widget grid) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    prop_commit_edit_internal(grid, *s, true);
}

ALG_API void ALG_CALL algui_prop_grid_cancel_edit(alg_widget grid) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    prop_cancel_edit_internal(grid, *s);
}

ALG_API int32_t ALG_CALL algui_prop_grid_editing_row(alg_widget grid) {
    auto* s = prop_of(grid);
    return s != nullptr ? s->edit_row : -1;
}

ALG_API alg_widget ALG_CALL algui_prop_grid_edit_box(alg_widget grid) {
    auto* s = prop_of(grid);
    if (s == nullptr || s->edit_row < 0) return 0;
    return s->edit;
}

ALG_API int32_t ALG_CALL algui_prop_grid_open_popup(alg_widget grid, int32_t row) {
    auto* s = prop_of(grid);
    if (s == nullptr) return 0;
    return prop_open_popup_internal(grid, *s, row);
}

ALG_API const char* ALG_CALL algui_prop_grid_color_name(uint32_t color_argb,
                                                        int32_t transparent_default) {
    return classic_color_name(color_argb, transparent_default != 0);
}

ALG_API void ALG_CALL algui_prop_grid_on_select(alg_widget grid, algui_prop_grid_select_fn fn,
                                                void* user) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    s->on_select = fn;
    s->select_user = user;
}

ALG_API void ALG_CALL algui_prop_grid_on_change(alg_widget grid, algui_prop_grid_change_fn fn,
                                                void* user) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    s->on_change = fn;
    s->change_user = user;
}

ALG_API void ALG_CALL algui_prop_grid_on_action(alg_widget grid, algui_prop_grid_action_fn fn,
                                                void* user) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    s->on_action = fn;
    s->action_user = user;
}

ALG_API void ALG_CALL algui_prop_grid_on_context_menu(alg_widget grid,
                                                      algui_prop_grid_context_menu_fn fn,
                                                      void* user) {
    auto* s = prop_of(grid);
    if (s == nullptr) return;
    s->on_context_menu = fn;
    s->context_menu_user = user;
}

} // extern "C"

int32_t algui_property_grid_ctl_register_self(alg_engine engine) {
    if (engine == 0) return 0;
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_PROPERTY_GRID;
    cls.user_data_size = sizeof(PropGridState);
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &prop_grid_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) != 0 ? 1 : 0;
}

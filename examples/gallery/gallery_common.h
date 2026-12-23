// 控件画廊的公共样式、窗口和属性编辑器。
#pragma once

#include <algui/algui.h>
#include <algui/algui_decl.h>
#include <algui/algui_dock.h>
#include <algui/algui_extras.h>
#include <algui/algui_mdi.h>
#include <algui/algui_office.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace gallery {

inline constexpr alg_color rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return alg_color{r, g, b, a};
}

inline uint32_t color_to_argb24(alg_color c) {
    return (static_cast<uint32_t>(c.r) << 16) |
           (static_cast<uint32_t>(c.g) << 8) |
           static_cast<uint32_t>(c.b);
}

inline alg_color argb24_to_color(uint32_t rgb, uint8_t a = 255) {
    return alg_color{
        static_cast<uint8_t>((rgb >> 16) & 0xFFu),
        static_cast<uint8_t>((rgb >> 8) & 0xFFu),
        static_cast<uint8_t>(rgb & 0xFFu),
        a
    };
}

inline const char* body_font() {
#if defined(_WIN32)
    return "Microsoft YaHei UI";
#else
    return "Noto Sans CJK SC";
#endif
}

inline const char* mono_font() {
#if defined(_WIN32)
    return "Consolas";
#else
    return "DejaVu Sans Mono";
#endif
}

inline alg_widget make_label(alg_widget parent, float x, float y, float w, float h,
                             const char* text, float sz = 12.5f,
                             alg_color col = rgba(30, 41, 59), int32_t weight = 400) {
    const alg_rect r{x, y, w, h};
    alg_widget lbl = alg_label_create(parent, &r, text);
    alg_widget_set_font_family(lbl, body_font());
    alg_widget_set_font_size(lbl, sz);
    alg_widget_set_font_weight(lbl, weight);
    alg_widget_set_text_color(lbl, col);
    return lbl;
}

inline alg_widget make_btn(alg_widget parent, float x, float y, float w, float h,
                           const char* text, alg_color bg = rgba(238, 242, 248),
                           alg_color fg = rgba(30, 41, 59), float radius = 6.0f,
                           alg_color border = rgba(203, 213, 225), float border_w = 1.0f) {
    const alg_rect r{x, y, w, h};
    alg_widget b = alg_button_create(parent, &r, text);
    alg_widget_set_font_family(b, body_font());
    alg_widget_set_font_size(b, 12.0f);
    auto shift = [](alg_color c, int d) -> alg_color {
        if (c.a == 0) return alg_color{15, 23, 42, static_cast<uint8_t>(d < -18 ? 44 : 26)};
        auto cl = [](int v) -> uint8_t { return static_cast<uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v)); };
        return alg_color{cl(c.r + d), cl(c.g + d), cl(c.b + d), c.a};
    };
    alg_button_theme t{};
    alg_button_get_default_theme(&t);
    t.bg[ALG_STATE_NORMAL]   = bg;
    t.bg[ALG_STATE_HOVER]    = shift(bg, -12);
    t.bg[ALG_STATE_PRESSED]  = shift(bg, -24);
    t.bg[ALG_STATE_CHECKED]  = shift(bg, -18);
    t.bg[ALG_STATE_DISABLED] = rgba(226, 232, 240);
    t.bg[ALG_STATE_FOCUSED]  = bg;
    for (int i = 0; i < ALG_STATE_COUNT; ++i) {
        t.text[i] = (i == ALG_STATE_DISABLED) ? rgba(148, 163, 184) : fg;
        t.border[i] = (i == ALG_STATE_FOCUSED) ? rgba(37, 99, 235) : border;
    }
    t.radius = radius;
    t.border_width = border_w;
    t.text_padding_x = 8.0f;
    alg_button_set_theme(b, &t);
    return b;
}

inline alg_widget make_panel(alg_widget parent, float x, float y, float w, float h,
                             alg_color bg = rgba(255, 255, 255),
                             alg_color border = rgba(216, 224, 236), float radius = 8.0f) {
    const alg_rect r{x, y, w, h};
    alg_widget c = alg_widget_create_ex(parent, ALGUI_CLASS_GROUP_BOX, &r);
    alg_widget_set_style_color(c, ALG_STYLE_BACKGROUND, bg, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_color(c, ALG_STYLE_BORDER_COLOR, border, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(c, ALG_STYLE_BORDER_WIDTH, 1.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(c, ALG_STYLE_BORDER_RADIUS, radius, ALG_STYLE_ANY_STATE);
    return c;
}

inline void style_cjk(alg_widget w, float sz = 12.5f) {
    if (!w) return;
    alg_widget_set_font_family(w, body_font());
    alg_widget_set_font_size(w, sz);
}

inline void alg_button_on_click(alg_widget w, alg_click_fn fn, void* user) {
    alg_widget_on_click(w, fn, user);
}

// ============================================================================
//  子窗通用生命期基类 & 通用样式配置面板（基于 algui.property_grid）
// ============================================================================
struct DemoStateBase {
    virtual ~DemoStateBase() = default;
};

enum class PropBindKind : int32_t {
    Category = 0,
    ColorStyle,    // style_key + style_state
    NumberStyle,   // style_key + style_state (float)
    BoolStyle,     // style_key + style_state (0/1)
    EnumStyle,     // enum index -> enum_values[idx] -> style_key
    Enabled,       // alg_widget_set_enabled
    CustomBool,
    CustomInt,
    CustomEnum,
    CustomColor,
};

struct PropItem {
    PropBindKind kind = PropBindKind::ColorStyle;
    std::string  name;
    std::string  desc;
    std::string  style_key;
    int32_t      style_state = ALG_STYLE_ANY_STATE;
    alg_color    def_color{30, 41, 59, 255};
    float        def_num = 0.0f;
    float        min_num = 0.0f;
    float        max_num = 100.0f;
    int32_t      def_bool = 0;
    std::string  enum_options;        // '\n' separated
    std::vector<float> enum_values;
    int32_t      def_enum = 0;
    int32_t      grid_row = -1;
    std::function<void(const std::vector<alg_widget>&, int32_t)>   on_int;
    std::function<void(const std::vector<alg_widget>&, alg_color)> on_color;
};

struct StyleThemePreset {
    const char* name;
    alg_color   bg;
    alg_color   fg;
    alg_color   hover_bg;
    alg_color   pressed_bg;
    alg_color   border_normal;
    alg_color   border_focus;
    alg_color   sel_bg;
    alg_color   sel_fg;
    alg_color   accent;
    alg_color   caret;
};

inline const StyleThemePreset kPresets[4] = {
    {
        "浅色",
        rgba(255, 255, 255), rgba(30, 41, 59), rgba(238, 244, 252), rgba(219, 232, 250),
        rgba(203, 213, 225), rgba(37, 99, 235), rgba(219, 234, 254), rgba(29, 78, 216),
        rgba(37, 99, 235), rgba(37, 99, 235)
    },
    {
        "暗黑",
        rgba(30, 34, 42), rgba(236, 240, 248), rgba(45, 51, 64), rgba(56, 64, 80),
        rgba(68, 76, 92), rgba(96, 165, 250), rgba(37, 78, 146), rgba(255, 255, 255),
        rgba(96, 165, 250), rgba(96, 165, 250)
    },
    {
        "暖琥珀",
        rgba(255, 250, 240), rgba(92, 48, 12), rgba(254, 240, 212), rgba(253, 224, 174),
        rgba(226, 184, 128), rgba(217, 119, 6), rgba(254, 215, 170), rgba(124, 45, 18),
        rgba(217, 119, 6), rgba(194, 65, 12)
    },
    {
        "护眼绿",
        rgba(240, 250, 244), rgba(20, 62, 42), rgba(220, 244, 230), rgba(194, 234, 212),
        rgba(154, 208, 178), rgba(22, 163, 74), rgba(187, 247, 208), rgba(20, 83, 45),
        rgba(22, 163, 74), rgba(21, 128, 61)
    },
};

struct StyleInspector {
    alg_widget              grid = 0;
    alg_widget              desc_lbl = 0;
    alg_widget              log_lbl = 0;
    std::vector<alg_widget> targets;
    std::vector<PropItem>   items;
    std::function<void()>   on_after_change;

    void add_category(const char* title) {
        PropItem p{};
        p.kind = PropBindKind::Category;
        p.name = title;
        p.desc = title;
        items.push_back(std::move(p));
    }

    void add_color(const char* name, const char* style_key, alg_color def,
                   int32_t state = ALG_STYLE_ANY_STATE, const char* extra_desc = nullptr) {
        PropItem p{};
        p.kind = PropBindKind::ColorStyle;
        p.name = name;
        p.style_key = style_key;
        p.style_state = state;
        p.def_color = def;
        p.desc = std::string(name) + " — CSS: " + style_key;
        if (state == ALG_STATE_NORMAL) p.desc += " (:normal)";
        else if (state == ALG_STATE_HOVER) p.desc += " (:hover)";
        else if (state == ALG_STATE_PRESSED) p.desc += " (:pressed)";
        else if (state == ALG_STATE_FOCUSED) p.desc += " (:focused)";
        else if (state == ALG_STATE_CHECKED) p.desc += " (:checked)";
        if (extra_desc && extra_desc[0]) p.desc += std::string(" | ") + extra_desc;
        items.push_back(std::move(p));
    }

    void add_number(const char* name, const char* style_key, float def, float lo, float hi,
                    int32_t state = ALG_STYLE_ANY_STATE) {
        PropItem p{};
        p.kind = PropBindKind::NumberStyle;
        p.name = name;
        p.style_key = style_key;
        p.style_state = state;
        p.def_num = def;
        p.min_num = lo;
        p.max_num = hi;
        p.desc = std::string(name) + " — CSS: " + style_key + " (" +
                 std::to_string(static_cast<int>(lo)) + ".." +
                 std::to_string(static_cast<int>(hi)) + ")";
        items.push_back(std::move(p));
    }

    void add_bool_style(const char* name, const char* style_key, bool def,
                        int32_t state = ALG_STYLE_ANY_STATE) {
        PropItem p{};
        p.kind = PropBindKind::BoolStyle;
        p.name = name;
        p.style_key = style_key;
        p.style_state = state;
        p.def_bool = def ? 1 : 0;
        p.desc = std::string(name) + " — CSS: " + style_key + " (0/1)";
        items.push_back(std::move(p));
    }

    void add_enum_style(const char* name, const char* style_key, const char* options_nl,
                        std::vector<float> vals, int32_t def_idx) {
        PropItem p{};
        p.kind = PropBindKind::EnumStyle;
        p.name = name;
        p.style_key = style_key;
        p.enum_options = options_nl;
        p.enum_values = std::move(vals);
        p.def_enum = def_idx;
        p.desc = std::string(name) + " — CSS: " + style_key;
        items.push_back(std::move(p));
    }

    void add_enabled(bool def = true) {
        PropItem p{};
        p.kind = PropBindKind::Enabled;
        p.name = "启用交互";
        p.def_bool = def ? 1 : 0;
        p.desc = "切换目标控件的禁用/启用态（alg_widget_set_enabled）";
        items.push_back(std::move(p));
    }

    void add_custom_bool(const char* name, const char* desc, bool def,
                         std::function<void(const std::vector<alg_widget>&, int32_t)> fn) {
        PropItem p{};
        p.kind = PropBindKind::CustomBool;
        p.name = name;
        p.desc = desc;
        p.def_bool = def ? 1 : 0;
        p.on_int = std::move(fn);
        items.push_back(std::move(p));
    }

    void add_custom_int(const char* name, const char* desc, int32_t def, int32_t lo, int32_t hi,
                        std::function<void(const std::vector<alg_widget>&, int32_t)> fn) {
        PropItem p{};
        p.kind = PropBindKind::CustomInt;
        p.name = name;
        p.desc = desc;
        p.def_num = static_cast<float>(def);
        p.min_num = static_cast<float>(lo);
        p.max_num = static_cast<float>(hi);
        p.on_int = std::move(fn);
        items.push_back(std::move(p));
    }

    void add_custom_enum(const char* name, const char* desc, const char* options_nl, int32_t def,
                         std::function<void(const std::vector<alg_widget>&, int32_t)> fn) {
        PropItem p{};
        p.kind = PropBindKind::CustomEnum;
        p.name = name;
        p.desc = desc;
        p.enum_options = options_nl;
        p.def_enum = def;
        p.on_int = std::move(fn);
        items.push_back(std::move(p));
    }

    void add_custom_color(const char* name, const char* desc, alg_color def,
                          std::function<void(const std::vector<alg_widget>&, alg_color)> fn) {
        PropItem p{};
        p.kind = PropBindKind::CustomColor;
        p.name = name;
        p.desc = desc;
        p.def_color = def;
        p.on_color = std::move(fn);
        items.push_back(std::move(p));
    }

    void add_common_appearance(alg_color bg = rgba(255, 255, 255),
                               alg_color fg = rgba(30, 41, 59),
                               alg_color bd_norm = rgba(203, 213, 225),
                               alg_color bd_focus = rgba(37, 99, 235),
                               float radius = 6.0f, float font_sz = 13.0f) {
        add_category("基础外观与边框");
        add_color("背景色", ALG_STYLE_BACKGROUND, bg, ALG_STATE_NORMAL);
        add_color("前景色/文字色", ALG_STYLE_TEXT_COLOR, fg, ALG_STYLE_ANY_STATE);
        add_color("边框默认色", ALG_STYLE_BORDER_COLOR, bd_norm, ALG_STATE_NORMAL);
        add_color("边框焦点色", ALG_STYLE_BORDER_COLOR, bd_focus, ALG_STATE_FOCUSED);
        add_number("圆角半径", ALG_STYLE_BORDER_RADIUS, radius, 0.0f, 24.0f);
        add_number("边框宽度", ALG_STYLE_BORDER_WIDTH, 1.0f, 0.0f, 6.0f);
        add_number("字号(pt)", ALG_STYLE_FONT_SIZE, font_sz, 9.0f, 26.0f);
        add_enum_style("字重", ALG_STYLE_FONT_WEIGHT, "常规 (400)\n半粗 (600)\n粗体 (700)",
                       {400.0f, 600.0f, 700.0f}, 0);
    }

    static std::string enum_option_at(const std::string& opts, int32_t idx) {
        int32_t cur = 0;
        size_t pos = 0;
        while (pos <= opts.size()) {
            const size_t nl = opts.find('\n', pos);
            const std::string tok = (nl == std::string::npos) ? opts.substr(pos)
                                                              : opts.substr(pos, nl - pos);
            if (cur == idx) return tok;
            if (nl == std::string::npos) break;
            pos = nl + 1;
            ++cur;
        }
        return "";
    }

    static int32_t enum_index_of(const std::string& opts, const char* val) {
        if (!val) return 0;
        int32_t cur = 0;
        size_t pos = 0;
        while (pos <= opts.size()) {
            const size_t nl = opts.find('\n', pos);
            const std::string tok = (nl == std::string::npos) ? opts.substr(pos)
                                                              : opts.substr(pos, nl - pos);
            if (tok == val) return cur;
            if (nl == std::string::npos) break;
            pos = nl + 1;
            ++cur;
        }
        return 0;
    }

    void apply_item_color(const PropItem& it, alg_color c) {
        if (it.kind == PropBindKind::ColorStyle) {
            for (alg_widget t : targets) {
                if (!t) continue;
                alg_widget_set_style_color(t, it.style_key.c_str(), c, it.style_state);
                if (alg_widget_kind_of(t) == ALG_WIDGET_BUTTON &&
                    it.style_state == ALG_STYLE_ANY_STATE) {
                    for (int s = 0; s < ALG_STATE_COUNT; ++s) {
                        alg_widget_set_style_color(t, it.style_key.c_str(), c, s);
                    }
                }
                alg_widget_invalidate(t);
            }
        } else if (it.kind == PropBindKind::CustomColor && it.on_color) {
            it.on_color(targets, c);
        }
    }

    void apply_item_number(const PropItem& it, float v) {
        v = std::clamp(v, it.min_num, it.max_num);
        if (it.kind == PropBindKind::NumberStyle) {
            for (alg_widget t : targets) {
                if (!t) continue;
                alg_widget_set_style_number(t, it.style_key.c_str(), v, it.style_state);
                if (it.style_key == ALG_STYLE_FONT_SIZE) alg_widget_set_font_size(t, v);
                alg_widget_invalidate(t);
            }
        } else if (it.kind == PropBindKind::CustomInt && it.on_int) {
            it.on_int(targets, static_cast<int32_t>(std::lround(v)));
        }
    }

    void apply_item_bool(const PropItem& it, int32_t b) {
        if (it.kind == PropBindKind::BoolStyle) {
            for (alg_widget t : targets) {
                if (!t) continue;
                alg_widget_set_style_number(t, it.style_key.c_str(), b ? 1.0f : 0.0f, it.style_state);
                alg_widget_invalidate(t);
            }
        } else if (it.kind == PropBindKind::Enabled) {
            for (alg_widget t : targets) {
                if (!t) continue;
                alg_widget_set_enabled(t, b ? 1 : 0);
                alg_widget_invalidate(t);
            }
        } else if (it.kind == PropBindKind::CustomBool && it.on_int) {
            it.on_int(targets, b ? 1 : 0);
        }
    }

    void apply_item_enum(const PropItem& it, int32_t idx) {
        if (it.kind == PropBindKind::EnumStyle) {
            if (idx < 0 || idx >= static_cast<int32_t>(it.enum_values.size())) return;
            const float v = it.enum_values[static_cast<size_t>(idx)];
            for (alg_widget t : targets) {
                if (!t) continue;
                alg_widget_set_style_number(t, it.style_key.c_str(), v, it.style_state);
                if (it.style_key == ALG_STYLE_FONT_WEIGHT) {
                    alg_widget_set_font_weight(t, static_cast<int32_t>(v));
                }
                alg_widget_invalidate(t);
            }
        } else if (it.kind == PropBindKind::CustomEnum && it.on_int) {
            it.on_int(targets, idx);
        }
    }

    void reset_all() {
        for (const auto& it : items) {
            switch (it.kind) {
                case PropBindKind::ColorStyle:
                case PropBindKind::CustomColor:
                    apply_item_color(it, it.def_color);
                    if (grid && it.grid_row >= 0) {
                        algui_prop_grid_set_color(grid, it.grid_row, color_to_argb24(it.def_color));
                    }
                    break;
                case PropBindKind::NumberStyle:
                case PropBindKind::CustomInt:
                    apply_item_number(it, it.def_num);
                    if (grid && it.grid_row >= 0) {
                        char b[32];
                        std::snprintf(b, sizeof(b), "%d", static_cast<int>(std::lround(it.def_num)));
                        algui_prop_grid_set_value(grid, it.grid_row, b);
                    }
                    break;
                case PropBindKind::BoolStyle:
                case PropBindKind::Enabled:
                case PropBindKind::CustomBool:
                    apply_item_bool(it, it.def_bool);
                    if (grid && it.grid_row >= 0) {
                        algui_prop_grid_set_value(grid, it.grid_row, it.def_bool ? "真" : "假");
                    }
                    break;
                case PropBindKind::EnumStyle:
                case PropBindKind::CustomEnum:
                    apply_item_enum(it, it.def_enum);
                    if (grid && it.grid_row >= 0) {
                        algui_prop_grid_set_value(grid, it.grid_row,
                                                  enum_option_at(it.enum_options, it.def_enum).c_str());
                    }
                    break;
                default:
                    break;
            }
        }
        if (on_after_change) on_after_change();
        if (log_lbl) alg_widget_set_text(log_lbl, "已重置为默认配色与属性");
    }

    void apply_preset(int32_t preset_idx) {
        if (preset_idx < 0 || preset_idx >= 4) return;
        const auto& pr = kPresets[preset_idx];
        for (const auto& it : items) {
            if (it.kind != PropBindKind::ColorStyle && it.kind != PropBindKind::CustomColor) continue;
            alg_color chosen = it.def_color;
            bool matched = true;
            const std::string& k = it.style_key;
            if (k == ALG_STYLE_BACKGROUND && it.style_state == ALG_STATE_HOVER) chosen = pr.hover_bg;
            else if (k == ALG_STYLE_BACKGROUND && it.style_state == ALG_STATE_PRESSED) chosen = pr.pressed_bg;
            else if (k == ALG_STYLE_BACKGROUND || k == ALGUI_STYLE_COMBO_POPUP_BG ||
                     k == ALGUI_STYLE_ROLL_ITEM_BG || k == ALGUI_STYLE_PROP_CELL_BG) chosen = pr.bg;
            else if (k == ALG_STYLE_TEXT_COLOR || k == ALGUI_STYLE_COMBO_TEXT ||
                     k == ALGUI_STYLE_LIST_TEXT_COLOR || k == ALGUI_STYLE_ROLL_ITEM_TEXT ||
                     k == ALGUI_STYLE_ROLL_HEADER_TEXT) chosen = pr.fg;
            else if (k == ALG_STYLE_BORDER_COLOR && it.style_state == ALG_STATE_FOCUSED) chosen = pr.border_focus;
            else if (k == ALG_STYLE_BORDER_COLOR || k == ALGUI_STYLE_COMBO_POPUP_BORDER ||
                     k == ALGUI_STYLE_ROLL_LINE_COLOR || k == ALGUI_STYLE_LIST_LINE_COLOR) chosen = pr.border_normal;
            else if (k == ALGUI_STYLE_SELECTION_COLOR || k == ALGUI_STYLE_COMBO_SELECT_BG ||
                     k == ALGUI_STYLE_LIST_SELECT_COLOR || k == ALGUI_STYLE_LIST_CELL_SELECT_COLOR ||
                     k == ALGUI_STYLE_ROLL_ITEM_SELECTED) chosen = pr.sel_bg;
            else if (k == ALGUI_STYLE_SELECTION_TEXT_COLOR || k == ALGUI_STYLE_ROLL_ITEM_SEL_TEXT) chosen = pr.sel_fg;
            else if (k == ALGUI_STYLE_SELECTION_BLURRED_COLOR) chosen = (preset_idx == 1) ? rgba(58, 70, 92) : pr.hover_bg;
            else if (k == ALGUI_STYLE_SELECTION_BLURRED_TEXT_COLOR) chosen = pr.fg;
            else if (k == ALGUI_STYLE_CARET_COLOR) chosen = pr.caret;
            else if (k == ALGUI_STYLE_ROLL_HEADER_BG || k == ALGUI_STYLE_LIST_HEADER_COLOR ||
                     k == ALGUI_STYLE_COMBO_HOVER_BG || k == ALGUI_STYLE_ROLL_ITEM_HOVER) chosen = pr.hover_bg;
            else if (k == ALGUI_STYLE_PROGRESS_COLOR || k == ALGUI_STYLE_ROLL_ACCENT ||
                     k == ALGUI_STYLE_SPINNER_COLOR || k == ALGUI_STYLE_HYPERLINK_COLOR ||
                     k == ALGUI_STYLE_CHECK_COLOR || k == ALGUI_STYLE_COMBO_ARROW) chosen = pr.accent;
            else if (it.kind == PropBindKind::CustomColor) chosen = pr.accent;
            else matched = false;

            if (matched) {
                apply_item_color(it, chosen);
                if (grid && it.grid_row >= 0) {
                    algui_prop_grid_set_color(grid, it.grid_row, color_to_argb24(chosen));
                }
            }
        }
        if (on_after_change) on_after_change();
        if (log_lbl) {
            std::string msg = std::string("已应用主题预设：「") + pr.name + "」";
            alg_widget_set_text(log_lbl, msg.c_str());
        }
    }

    void build_panel(alg_widget root, float x, float y, float w, float h) {
        make_panel(root, x, y, w, h, rgba(255, 255, 255), rgba(212, 222, 236), 8.0f);
        make_label(root, x + 12, y + 8, w - 24, 20, "外观与属性", 13.0f,
                   rgba(15, 23, 42), 700);

        // 顶部一键主题预设按钮条（浅色 / 暗黑 / 暖琥珀 / 护眼绿 / 重置）
        const float bw = (w - 24.0f - 16.0f) / 5.0f;
        const alg_color preset_bg[4] = {
            rgba(241, 245, 249), rgba(30, 41, 59), rgba(254, 243, 199), rgba(220, 252, 231)
        };
        const alg_color preset_fg[4] = {
            rgba(30, 41, 59), rgba(248, 250, 252), rgba(146, 64, 14), rgba(22, 101, 52)
        };
        for (int i = 0; i < 4; ++i) {
            alg_widget pb = make_btn(root, x + 12.0f + static_cast<float>(i) * (bw + 4.0f),
                                     y + 32.0f, bw, 24.0f, kPresets[i].name,
                                     preset_bg[i], preset_fg[i], 5.0f);
            alg_widget_set_font_size(pb, 11.0f);
            if (i == 0) {
                alg_button_on_click(pb, [](alg_widget, void* u) {
                    static_cast<StyleInspector*>(u)->apply_preset(0);
                }, this);
            } else if (i == 1) {
                alg_button_on_click(pb, [](alg_widget, void* u) {
                    static_cast<StyleInspector*>(u)->apply_preset(1);
                }, this);
            } else if (i == 2) {
                alg_button_on_click(pb, [](alg_widget, void* u) {
                    static_cast<StyleInspector*>(u)->apply_preset(2);
                }, this);
            } else {
                alg_button_on_click(pb, [](alg_widget, void* u) {
                    static_cast<StyleInspector*>(u)->apply_preset(3);
                }, this);
            }
        }
        alg_widget rb = make_btn(root, x + 12.0f + 4.0f * (bw + 4.0f), y + 32.0f, bw, 24.0f,
                                 "重置", rgba(254, 226, 226), rgba(185, 28, 28), 5.0f);
        alg_widget_set_font_size(rb, 11.0f);
        alg_button_on_click(rb, [](alg_widget, void* u) {
            static_cast<StyleInspector*>(u)->reset_all();
        }, this);

        // 中间：现代化 algui.property_grid 属性表
        const float grid_y = y + 64.0f;
        const float grid_h = std::max(120.0f, h - 122.0f);
        const alg_rect grc{x + 10.0f, grid_y, w - 20.0f, grid_h};
        grid = algui_prop_grid_create(root, &grc);
        style_cjk(grid, 11.5f);
        alg_widget_set_style_number(grid, ALGUI_STYLE_PROP_BORDER_STYLE, 1.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(grid, ALGUI_STYLE_PROP_ROW_HEIGHT, 24.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(grid, ALGUI_STYLE_PROP_NAME_WIDTH, 118.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_BG, rgba(248, 250, 252), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_CELL_BG, rgba(255, 255, 255), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_LINE_COLOR, rgba(226, 232, 240), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_TEXT_COLOR, rgba(51, 65, 85), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_VALUE_COLOR, rgba(15, 23, 42), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_SEL_BG, rgba(219, 234, 254), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_SEL_TEXT, rgba(29, 78, 216), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_CATEGORY_BG, rgba(238, 243, 250), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_CATEGORY_FG, rgba(30, 58, 138), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_GUTTER_BG, rgba(241, 245, 249), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(grid, ALGUI_STYLE_PROP_ACCENT, rgba(37, 99, 235), ALG_STYLE_ANY_STATE);

        for (size_t i = 0; i < items.size(); ++i) {
            auto& it = items[i];
            algui_prop_row_desc d{};
            d.struct_size = sizeof(d);
            d.name_utf8 = it.name.c_str();
            d.description_utf8 = it.desc.c_str();
            d.user_data = reinterpret_cast<void*>(static_cast<uintptr_t>(i));
            char num_buf[32]{};
            std::string enum_val;
            switch (it.kind) {
                case PropBindKind::Category:
                    d.kind = ALGUI_PROP_CATEGORY;
                    break;
                case PropBindKind::ColorStyle:
                case PropBindKind::CustomColor:
                    d.kind = ALGUI_PROP_COLOR;
                    d.color_argb = color_to_argb24(it.def_color);
                    break;
                case PropBindKind::NumberStyle:
                case PropBindKind::CustomInt:
                    d.kind = ALGUI_PROP_INT;
                    std::snprintf(num_buf, sizeof(num_buf), "%d",
                                  static_cast<int>(std::lround(it.def_num)));
                    d.value_utf8 = num_buf;
                    break;
                case PropBindKind::BoolStyle:
                case PropBindKind::Enabled:
                case PropBindKind::CustomBool:
                    d.kind = ALGUI_PROP_BOOL;
                    d.value_utf8 = it.def_bool ? "真" : "假";
                    break;
                case PropBindKind::EnumStyle:
                case PropBindKind::CustomEnum:
                    d.kind = ALGUI_PROP_ENUM;
                    d.options_utf8 = it.enum_options.c_str();
                    enum_val = enum_option_at(it.enum_options, it.def_enum);
                    d.value_utf8 = enum_val.c_str();
                    break;
            }
            it.grid_row = algui_prop_grid_add_row(grid, &d);
        }

        // 底部说明区（显示选中项的 CSS 属性名与说明）
        make_panel(root, x + 10.0f, grid_y + grid_h + 6.0f, w - 20.0f, 44.0f,
                   rgba(248, 250, 252), rgba(226, 232, 240), 5.0f);
        desc_lbl = make_label(root, x + 16.0f, grid_y + grid_h + 10.0f, w - 32.0f, 36.0f,
                              "修改颜色或数值，左侧会立即更新。",
                              11.0f, rgba(71, 85, 105), 400);
        alg_widget_set_text_wrap(desc_lbl, 1);

        algui_prop_grid_on_select(
            grid,
            [](alg_widget g, int32_t row, void* user) {
                auto* self = static_cast<StyleInspector*>(user);
                if (!self || !self->desc_lbl) return;
                const char* desc = algui_prop_grid_row_description(g, row);
                if (desc && desc[0]) alg_widget_set_text(self->desc_lbl, desc);
            },
            this);

        algui_prop_grid_on_change(
            grid,
            [](alg_widget g, int32_t row, const char* val, uint32_t col_argb, void* user) {
                auto* self = static_cast<StyleInspector*>(user);
                if (!self) return;
                const size_t idx = static_cast<size_t>(
                    reinterpret_cast<uintptr_t>(algui_prop_grid_row_user_data(g, row)));
                if (idx >= self->items.size()) return;
                const auto& it = self->items[idx];
                switch (it.kind) {
                    case PropBindKind::ColorStyle:
                    case PropBindKind::CustomColor: {
                        const alg_color c = (col_argb == ALGUI_PROP_COLOR_DEFAULT ||
                                             col_argb == ALGUI_PROP_COLOR_UNSET)
                            ? it.def_color : argb24_to_color(col_argb);
                        self->apply_item_color(it, c);
                        break;
                    }
                    case PropBindKind::NumberStyle:
                    case PropBindKind::CustomInt: {
                        const float v = val ? static_cast<float>(std::atof(val)) : it.def_num;
                        self->apply_item_number(it, v);
                        break;
                    }
                    case PropBindKind::BoolStyle:
                    case PropBindKind::Enabled:
                    case PropBindKind::CustomBool: {
                        const bool on = (val != nullptr &&
                                         (std::strcmp(val, "真") == 0 ||
                                          std::strcmp(val, "1") == 0 ||
                                          std::strcmp(val, "true") == 0));
                        self->apply_item_bool(it, on ? 1 : 0);
                        break;
                    }
                    case PropBindKind::EnumStyle:
                    case PropBindKind::CustomEnum: {
                        const int32_t ei = enum_index_of(it.enum_options, val);
                        self->apply_item_enum(it, ei);
                        break;
                    }
                    default:
                        break;
                }
                if (self->on_after_change) self->on_after_change();
                if (self->log_lbl) {
                    std::string m = "属性已更新：" + it.name + " = " + (val ? val : "");
                    alg_widget_set_text(self->log_lbl, m.c_str());
                }
            },
            this);
    }
};

struct SubWindowCtx {
    alg_window                      win = 0;
    alg_widget                      root = 0;
    alg_widget                      status_lbl = 0;
    StyleInspector                  inspector;
    std::unique_ptr<DemoStateBase>  demo_state;
    std::vector<alg_image>          owned_images;
    std::function<void()>           on_closed_notify;

    ~SubWindowCtx() {
        demo_state.reset();
        for (alg_image img : owned_images) {
            if (img) alg_image_destroy(img);
        }
    }
};

struct SubWindowSpec {
    const char* title;
    const char* subtitle;
    int32_t     width = 880;
    int32_t     height = 560;
    bool        with_inspector = true;
};

using SubWindowBuilder = std::function<void(SubWindowCtx& ctx, alg_engine engine,
                                            const alg_rect& stage_rect)>;

// 创建统一的演示子窗（左：真实控件交互台 + 状态栏；右：全属性实时样式配置器）
alg_window open_demo_subwindow(alg_engine engine, alg_window owner,
                               const SubWindowSpec& spec,
                               const SubWindowBuilder& builder,
                               SubWindowCtx** out_ctx = nullptr,
                               std::function<void()> on_close = nullptr);

// 构造演示用程序化 BGRA 图标/九宫格/轮播图（零外部资源依赖）
alg_image make_procedural_icon(alg_engine engine, alg_color c1, alg_color c2, int32_t glyph_kind);
alg_image make_procedural_banner(alg_engine engine, int32_t w, int32_t h,
                                 alg_color top, alg_color bottom, int32_t style_id);
alg_image make_procedural_nine_slice(alg_engine engine);

// 在启动器磁贴上绘制精致的矢量语义图标（零位图素材，高 DPI 锐利）
void draw_tile_vector_icon(alg_canvas* canvas, const alg_rect& box, int32_t icon_id,
                           alg_color accent);



// ---------------------------------------------------------------------------
//  演示条目目录（供 gallery_main.cpp 构建 10 列磁贴网格 + 分类筛选）
// ---------------------------------------------------------------------------
struct DemoEntry {
    int32_t          id = 0;
    int32_t          category = 0; // 0=基础输入, 1=选择容器, 2=导航布局, 3=反馈弹窗, 4=图表办公, 5=高阶系统
    int32_t          icon_id = 0;
    alg_color        accent{59, 130, 246, 255};
    const char*      tile_title = "";
    const char*      sub_title = "";
    const char*      sub_desc = "";
    SubWindowBuilder builder;
};

void register_basic_demos(std::vector<DemoEntry>& out);
void register_advanced_demos(std::vector<DemoEntry>& out);

} // namespace gallery

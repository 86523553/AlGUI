#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "extras_components.h"
#include "shared/extras_draw.h"
#include "shared/extras_util.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

// 一、状态

constexpr uint32_t kHotkeyMagic = 0x484B5921u;   // 'HKY!'

struct HotkeyBoxState {
    uint32_t magic = 0;
    int32_t key_code = 0;      ///< 平台原生键码（0 = 只有修饰键）
    int32_t mods = 0;          ///< ALGUI_HOTKEYF_* 位
    int32_t is_set = 0;        ///< 1 = 有一个热键（只有修饰键也算）
    int32_t has_focus = 0;     ///< 焦点在不在自己身上（画捕捉提示用）
    int32_t capturing = 0;     ///< 1 表示按下尚未确定

    // 热键组合规则。
    int32_t invalid_mods = 0;
    int32_t default_mods = 0;

    // 回调
    algui_hotkey_box_change_fn on_change = nullptr;
    void* change_user = nullptr;
};

static HotkeyBoxState* hotkey_of(alg_widget widget) {
    return static_cast<HotkeyBoxState*>(state_of(widget, kHotkeyMagic));
}

// 清除快捷键，并把按键交给外层处理。
static int32_t hotkey_is_forbidden(alg_widget /*self*/, int32_t key, int32_t key_code) {
    switch (key) {
        case ALG_KEY_ENTER:
        case ALG_KEY_TAB:
        case ALG_KEY_SPACE:
        case ALG_KEY_DELETE:
        case ALG_KEY_ESCAPE:
        case ALG_KEY_BACKSPACE:
            return 1;
        default:
            break;
    }
    // 左右 Windows 键使用各自的虚拟键码。
    if (key_code == 0x5B || key_code == 0x5C || key_code == 0x5D) return 1;
    return 0;
}

static int32_t hotkey_is_fun_key(int32_t key_code) {
    return key_code >= 0x70 && key_code <= 0x87;
}

static int32_t hotkey_is_num_key(int32_t key_code) {
    return key_code >= 0x60 && key_code <= 0x6F;
}

// 将事件中的修饰键合并为位掩码。
static int32_t hotkey_mods_from_event(const alg_widget_event_info* info) {
    int32_t m = 0;
    if (info->shift != 0) m |= ALGUI_HOTKEYF_SHIFT;
    if (info->ctrl != 0) m |= ALGUI_HOTKEYF_CONTROL;
    if (info->alt != 0) m |= ALGUI_HOTKEYF_ALT;
    return m;
}

static const char* hotkey_vk_name(int32_t vk) {
    if (vk >= 0x41 && vk <= 0x5A) {          // A..Z
        static char letters[26][2] = {};
        static bool init = false;
        if (!init) {
            for (int i = 0; i < 26; ++i) {
                letters[i][0] = static_cast<char>('A' + i);
                letters[i][1] = '\0';
            }
            init = true;
        }
        return letters[vk - 0x41];
    }
    if (vk >= 0x30 && vk <= 0x39) {          // 0..9
        static char digits[10][2] = {};
        static bool init = false;
        if (!init) {
            for (int i = 0; i < 10; ++i) {
                digits[i][0] = static_cast<char>('0' + i);
                digits[i][1] = '\0';
            }
            init = true;
        }
        return digits[vk - 0x30];
    }
    if (vk >= 0x70 && vk <= 0x87) {          // F1..F24
        static char fkeys[24][5] = {};
        static bool init = false;
        if (!init) {
            for (int i = 0; i < 24; ++i) {
                std::snprintf(fkeys[i], sizeof(fkeys[i]), "F%d", i + 1);
            }
            init = true;
        }
        return fkeys[vk - 0x70];
    }
    if (vk >= 0x60 && vk <= 0x69) {          // 小键盘 0..9
        static char numpad[10][8] = {};
        static bool init = false;
        if (!init) {
            for (int i = 0; i < 10; ++i) {
                std::snprintf(numpad[i], sizeof(numpad[i]), "NumPad%d", i);
            }
            init = true;
        }
        return numpad[vk - 0x60];
    }
    switch (vk) {
        case 0x08: return "Backspace";
        case 0x09: return "Tab";
        case 0x0D: return "Enter";
        case 0x10: return "Shift";
        case 0x11: return "Ctrl";
        case 0x12: return "Alt";
        case 0x13: return "Pause";
        case 0x14: return "CapsLock";
        case 0x1B: return "Esc";
        case 0x20: return "Space";
        case 0x21: return "PageUp";
        case 0x22: return "PageDown";
        case 0x23: return "End";
        case 0x24: return "Home";
        case 0x25: return "Left";
        case 0x26: return "Up";
        case 0x27: return "Right";
        case 0x28: return "Down";
        case 0x2C: return "PrintScreen";
        case 0x2D: return "Insert";
        case 0x2E: return "Delete";
        case 0x5B: return "Win";
        case 0x5C: return "Win";
        case 0x5D: return "Apps";
        case 0x6A: return "NumPad*";
        case 0x6B: return "NumPad+";
        case 0x6D: return "NumPad-";
        case 0x6E: return "NumPad.";
        case 0x6F: return "NumPad/";
        case 0xBA: return ";";
        case 0xBB: return "=";
        case 0xBC: return ",";
        case 0xBD: return "-";
        case 0xBE: return ".";
        case 0xBF: return "/";
        case 0xC0: return "`";
        case 0xDB: return "[";
        case 0xDC: return "\\";
        case 0xDD: return "]";
        case 0xDE: return "'";
        default: return nullptr;
    }
}

// 未知键名以十六进制显示。
static int32_t hotkey_write_key_name(int32_t key_code, char* buf, int32_t cap) {
    if (buf == nullptr || cap <= 0) return 0;
    if (key_code == 0) {                       // 只有修饰键：没有主键名
        buf[0] = '\0';
        return 0;
    }
    const char* name = hotkey_vk_name(key_code);
    if (name != nullptr) {
        const int32_t n = static_cast<int32_t>(std::strlen(name));
        if (n >= cap) return n;                // 装不下 ⇒ 返回需要的长度
        std::memcpy(buf, name, static_cast<size_t>(n) + 1);
        return n;
    }
    char tmp[24];
    std::snprintf(tmp, sizeof(tmp), "0x%02X", static_cast<unsigned>(key_code));
    const int32_t n = static_cast<int32_t>(std::strlen(tmp));
    if (n >= cap) return n;
    std::memcpy(buf, tmp, static_cast<size_t>(n) + 1);
    return n;
}

static std::string hotkey_display_text(const HotkeyBoxState& s) {
    if (s.is_set == 0) return std::string();
    std::string out;
    // 修饰键按 Ctrl、Shift、Alt 顺序显示。
    if ((s.mods & ALGUI_HOTKEYF_CONTROL) != 0) out += "Ctrl+";
    if ((s.mods & ALGUI_HOTKEYF_SHIFT) != 0) out += "Shift+";
    if ((s.mods & ALGUI_HOTKEYF_ALT) != 0) out += "Alt+";
    char name[32] = {};
    if (hotkey_write_key_name(s.key_code, name, sizeof(name)) > 0) out += name;
    // 只有修饰键且一个都没记上 ⇒ 空串（不该发生：is_set 时至少有 mods 或 key_code）
    return out;
}

static void hotkey_commit(alg_widget self, HotkeyBoxState& s, int32_t mods, int32_t key_code,
                   bool fire_notify) {
    const int32_t new_set = (mods != 0 || key_code != 0) ? 1 : 0;
    if (s.mods == mods && s.key_code == key_code && s.is_set == new_set) {
        return;                                 // 同值不重绘
    }
    s.mods = mods;
    s.key_code = key_code;
    s.is_set = new_set;
    alg_widget_invalidate(self);
    if (fire_notify && s.on_change != nullptr) {
        s.on_change(self, s.mods, s.key_code, s.change_user);
    }
}

// 功能键和数字键盘键不受组合规则限制。
static int32_t hotkey_apply_rules(const HotkeyBoxState& s, int32_t mods, int32_t key_code) {
    if (hotkey_is_fun_key(key_code) || hotkey_is_num_key(key_code)) return mods;
    if ((s.invalid_mods & mods) != 0) return s.default_mods;
    return mods;
}

// 五、控件过程

static int32_t ALG_CALL hotkey_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                    void* /*user*/) {
    void* raw = alg_widget_user_data(self);
    if (raw == nullptr) return 0;
    auto* s = static_cast<HotkeyBoxState*>(raw);
    if (event != ALG_WE_INIT && s->magic != kHotkeyMagic) return 0;

    switch (event) {
        case ALG_WE_INIT:
            s->magic = kHotkeyMagic;
            s->key_code = 0;
            s->mods = 0;
            s->is_set = 0;
            s->has_focus = 0;
            s->capturing = 0;
            s->invalid_mods = 0;
            s->default_mods = 0;
            s->on_change = nullptr;
            s->change_user = nullptr;
            return 1;

        case ALG_WE_FOCUS_IN:
            s->has_focus = 1;
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_FOCUS_OUT:
            s->has_focus = 0;
            s->capturing = 0;
            alg_widget_invalidate(self);
            return 1;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const alg_rect b = alg_widget_get_bounds(self);
            const alg_color bg = alg_widget_style_color(self, ALGUI_STYLE_HOTKEY_BG,
                                                        alg_color{252, 252, 253, 255},
                                                        ALG_STYLE_ANY_STATE);
            const alg_color fg = alg_widget_style_color(self, ALGUI_STYLE_HOTKEY_TEXT,
                                                        alg_color{32, 36, 42, 255},
                                                        ALG_STYLE_ANY_STATE);
            const alg_color bd = alg_widget_style_color(self, ALGUI_STYLE_HOTKEY_BORDER,
                                                        s->has_focus ? alg_color{58, 123, 213, 255}
                                                                     : alg_color{198, 203, 212, 255},
                                                        ALG_STYLE_ANY_STATE);
            alg_canvas_fill_rect(canvas, &b, bg);
            // 1px 边框（四根细矩形；与 number_box/取色字段同一手法，跨平台都稳）
            const alg_rect t{b.x, b.y, b.w, 1.0f};
            const alg_rect bo{b.x, b.y + b.h - 1.0f, b.w, 1.0f};
            const alg_rect l{b.x, b.y, 1.0f, b.h};
            const alg_rect r{b.x + b.w - 1.0f, b.y, 1.0f, b.h};
            alg_canvas_fill_rect(canvas, &t, bd);
            alg_canvas_fill_rect(canvas, &bo, bd);
            alg_canvas_fill_rect(canvas, &l, bd);
            alg_canvas_fill_rect(canvas, &r, bd);

            std::string text = hotkey_display_text(*s);
            if (text.empty()) {
                const int32_t show_ph = style_num(self, ALGUI_STYLE_HOTKEY_SHOW_PLACEHOLDER, 1.0f) != 0.0f
                                            ? 1
                                            : 0;
                if (show_ph != 0) text = s->has_focus ? "按下组合键…" : "未设置";
            }
            if (!text.empty()) {
                const alg_color tc = (s->is_set != 0 || s->has_focus != 0)
                                         ? fg
                                         : alg_color{150, 156, 166, 255};
                const alg_rect tr{b.x + 8.0f, b.y, b.w - 16.0f, b.h};
                alg_canvas_draw_text(canvas, self, text.c_str(), &tr, tc, ALG_ALIGN_LEFT,
                                     ALG_VALIGN_MIDDLE);
            }
            return 1;
        }

        case ALG_WE_KEY_DOWN: {
            // 不支持的按键清空当前组合。
            if (hotkey_is_forbidden(self, info->key, info->key_code) != 0) {
                hotkey_commit(self, *s, 0, 0, true);
                return 0;
            }
            int32_t key_code = info->key_code;
            const bool is_modifier_key = (info->key == ALG_KEY_SHIFT || info->key == ALG_KEY_CONTROL ||
                                          info->key == ALG_KEY_MENU);
            int32_t mods = hotkey_mods_from_event(info);
            if (is_modifier_key) {
                key_code = 0;
                // 事件中的修饰键掩码可能尚未包含刚按下的键。
                if (info->key == ALG_KEY_SHIFT) mods |= ALGUI_HOTKEYF_SHIFT;
                if (info->key == ALG_KEY_CONTROL) mods |= ALGUI_HOTKEYF_CONTROL;
                if (info->key == ALG_KEY_MENU) mods |= ALGUI_HOTKEYF_ALT;
            }
            // 允许"只有修饰键"的开关：关掉时，只按修饰键不产生热键
            if (style_num(self, ALGUI_STYLE_HOTKEY_ALLOW_MOD_ONLY, 1.0f) == 0.0f && key_code == 0) {
                return 1;                        // 吃掉但不记（避免落到窗口默认）
            }
            mods = hotkey_apply_rules(*s, mods, key_code);
            hotkey_commit(self, *s, mods, key_code, true);
            return 1;                            // 已处理：不冒泡
        }

        case ALG_WE_POINTER_DOWN:
            alg_widget_set_focus(self);
            return 1;

        case ALG_WE_CURSOR_QUERY:
            // 箭头光标（它是"按键捕捉框"，不是文本可编辑框）：这里明确回答 ARROW
            return static_cast<int32_t>(ALG_CURSOR_ARROW);

        default:
            return 0;
    }
}

alg_widget ALG_CALL algui_hotkey_box_create(alg_widget parent, const alg_rect* rect) {
    if (parent == 0 || rect == 0) return 0;
    return alg_widget_create_ex(parent, ALGUI_CLASS_HOTKEY_BOX, rect);
}

void ALG_CALL algui_hotkey_box_set(alg_widget widget, int32_t mods, int32_t key_code) {
    HotkeyBoxState* s = hotkey_of(widget);
    if (s == nullptr) return;
    hotkey_commit(widget, *s, mods, key_code, true);
}

int32_t ALG_CALL algui_hotkey_box_hotkey(alg_widget widget) {
    HotkeyBoxState* s = hotkey_of(widget);
    if (s == nullptr || s->is_set == 0) return 0;
    // 查询已设置的热键。
    return (s->mods & 0xFF) * 256 + (s->key_code & 0xFF);
}

int32_t ALG_CALL algui_hotkey_box_key_code(alg_widget widget) {
    HotkeyBoxState* s = hotkey_of(widget);
    return s == nullptr ? 0 : s->key_code;
}

int32_t ALG_CALL algui_hotkey_box_mods(alg_widget widget) {
    HotkeyBoxState* s = hotkey_of(widget);
    return s == nullptr ? 0 : s->mods;
}

int32_t ALG_CALL algui_hotkey_box_is_set(alg_widget widget) {
    HotkeyBoxState* s = hotkey_of(widget);
    return s == nullptr ? 0 : s->is_set;
}

void ALG_CALL algui_hotkey_box_clear(alg_widget widget) {
    HotkeyBoxState* s = hotkey_of(widget);
    if (s == nullptr) return;
    hotkey_commit(widget, *s, 0, 0, true);
}

void ALG_CALL algui_hotkey_box_set_rules(alg_widget widget, int32_t invalid_mods,
                                         int32_t default_mods) {
    HotkeyBoxState* s = hotkey_of(widget);
    if (s == nullptr) return;
    s->invalid_mods = invalid_mods;
    s->default_mods = default_mods;
}

int32_t ALG_CALL algui_hotkey_box_invalid_mods(alg_widget widget) {
    HotkeyBoxState* s = hotkey_of(widget);
    return s == nullptr ? 0 : s->invalid_mods;
}

int32_t ALG_CALL algui_hotkey_box_default_mods(alg_widget widget) {
    HotkeyBoxState* s = hotkey_of(widget);
    return s == nullptr ? 0 : s->default_mods;
}

int32_t ALG_CALL algui_hotkey_box_text(alg_widget widget, char* buf, int32_t cap) {
    HotkeyBoxState* s = hotkey_of(widget);
    if (s == nullptr || buf == nullptr || cap <= 0) return 0;
    const std::string text = hotkey_display_text(*s);
    const int32_t n = static_cast<int32_t>(text.size());
    if (n >= cap) return n;                       // 装不下 ⇒ 返回需要的长度
    std::memcpy(buf, text.c_str(), static_cast<size_t>(n) + 1);
    return n;
}

int32_t ALG_CALL algui_hotkey_box_key_name(int32_t key_code, char* buf, int32_t cap) {
    if (buf == nullptr || cap <= 0) return 0;
    return hotkey_write_key_name(key_code, buf, cap);
}

void ALG_CALL algui_hotkey_box_on_change(alg_widget widget, algui_hotkey_box_change_fn fn,
                                         void* user) {
    HotkeyBoxState* s = hotkey_of(widget);
    if (s == nullptr) return;
    s->on_change = fn;
    s->change_user = user;
}

int32_t algui_hotkey_box_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_HOTKEY_BOX;
    cls.user_data_size = static_cast<uint32_t>(sizeof(HotkeyBoxState));
    // 必须可聚焦：热键框自己吃键盘 —— 键事件只投给焦点控件
    cls.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &hotkey_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

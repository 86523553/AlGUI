// AlGUI 内置标准组件反射注册表（唯一元数据真源）
//
// 所有内置控件与扩展控件在此统一登记：
//   - 中文名称、分类、说明、默认尺寸、容器标记
//   - 属性表（含类型、默认值、分组线、枚举映射 "标签=值|..."）
//   - 事件表（规范英文键 + 中文事件名）
//   - 字符串化属性读写与事件绑定适配器
// 声明式层（alg_decl）、多语言绑定与外部可视化设计器均自动消费此注册表。
#include <algui/algui_extras.h>
#include "shared/reflect.h"
#include "shared/bar_reflection.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace {

using algui::extras::bar_reflection;
using algui::extras::menu_bar_reflection;

int32_t copy_str(std::string_view s, char* buf, int32_t cap) {
    const int32_t len = static_cast<int32_t>(s.size());
    if (buf && cap > 0) {
        const int32_t n = std::min(len, cap - 1);
        if (n > 0) std::memcpy(buf, s.data(), static_cast<size_t>(n));
        buf[n] = '\0';
    }
    return len;
}

std::string fmt_num(double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.10g", v);
    return buf;
}

bool to_bool(const char* s, bool fallback = false) {
    if (!s || !*s) return fallback;
    const std::string_view sv(s);
    if (sv == "1" || sv == "true" || sv == "TRUE" || sv == "真" || sv == "yes") return true;
    if (sv == "0" || sv == "false" || sv == "FALSE" || sv == "假" || sv == "no") return false;
    return std::strtod(s, nullptr) != 0.0;
}

double to_double(const char* s, double fallback = 0.0) {
    if (!s || !*s) return fallback;
    char* end = nullptr;
    const double d = std::strtod(s, &end);
    return (end != s && std::isfinite(d)) ? d : fallback;
}

int32_t to_int(const char* s, int32_t fallback = 0) {
    return static_cast<int32_t>(std::llround(to_double(s, static_cast<double>(fallback))));
}

std::string_view trim_sv(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}

std::vector<std::string> split_list(std::string_view s, char sep1 = '|', char sep2 = '\n') {
    std::vector<std::string> out;
    size_t pos = 0;
    while (pos <= s.size()) {
        size_t end = s.size();
        for (size_t i = pos; i < s.size(); ++i) {
            if (s[i] == sep1 || (sep2 != '\0' && s[i] == sep2)) { end = i; break; }
        }
        std::string_view seg = s.substr(pos, end - pos);
        while (!seg.empty() && (seg.front() == ' ' || seg.front() == '\t' || seg.front() == '\r')) seg.remove_prefix(1);
        while (!seg.empty() && (seg.back() == ' ' || seg.back() == '\t' || seg.back() == '\r')) seg.remove_suffix(1);
        if (!seg.empty()) out.emplace_back(seg);
        if (end == s.size()) break;
        pos = end + 1;
    }
    return out;
}

std::vector<float> parse_floats(std::string_view s) {
    std::vector<float> out;
    for (const auto& tok : split_list(s, ',', '|')) {
        char* end = nullptr;
        const float v = std::strtof(tok.c_str(), &end);
        if (end != tok.c_str() && std::isfinite(v)) out.push_back(v);
    }
    return out;
}

bool parse_ymd(const char* s, int32_t& y, int32_t& m, int32_t& d) {
    if (!s || !*s) return false;
    int yy = 0, mm = 0, dd = 0;
    if (std::sscanf(s, "%d-%d-%d", &yy, &mm, &dd) == 3 ||
        std::sscanf(s, "%d/%d/%d", &yy, &mm, &dd) == 3 ||
        std::sscanf(s, "%d年%d月%d日", &yy, &mm, &dd) == 3) {
        if (yy >= 1 && mm >= 1 && mm <= 12 && dd >= 1 && dd <= 31) {
            y = yy; m = mm; d = dd;
            return true;
        }
    }
    return false;
}

bool parse_color_simple(const char* s, alg_color& out) {
    if (!s || !*s) return false;
    if (algui_color_parse(s, &out)) return true;
    char* end = nullptr;
    const long long iv = std::strtoll(s, &end, 10);
    if (end != s && *end == '\0') {
        const uint32_t u = static_cast<uint32_t>(iv);
        out = {static_cast<uint8_t>(u & 0xFFu), static_cast<uint8_t>((u >> 8) & 0xFFu),
               static_cast<uint8_t>((u >> 16) & 0xFFu), 255};
        return true;
    }
    return false;
}

// ============================================================================
// 控件事件的同步参数视图，文本由触发方借出。
// ============================================================================

alg_event_value integer(int32_t n) {
    alg_event_value v{};
    v.kind = ALG_EVENT_INT;
    v.i32 = n;
    return v;
}
alg_event_value boolean(int32_t b) {
    auto v = integer(b != 0);
    v.kind = ALG_EVENT_BOOL;
    return v;
}
alg_event_value real(double n) {
    alg_event_value v{};
    v.kind = ALG_EVENT_DOUBLE;
    v.f64 = n;
    return v;
}
alg_event_value text(const char* s) {
    alg_event_value v{};
    v.kind = ALG_EVENT_TEXT;
    v.text_utf8 = s ? s : "";
    return v;
}
void emit(alg_widget w, void* slot, std::initializer_list<alg_event_value> args) {
    alg_widget_reflect_fire_event_ex(w, slot, args.begin(), static_cast<int32_t>(args.size()), nullptr);
}
void ALG_CALL fire_void(alg_widget w, void* slot) { alg_widget_reflect_fire_event(w, slot); }
void ALG_CALL fire_i32(alg_widget w, int32_t n, void* slot) { emit(w, slot, {integer(n)}); }
void ALG_CALL fire_bool(alg_widget w, int32_t b, void* slot) { emit(w, slot, {boolean(b)}); }
void ALG_CALL fire_checked(alg_widget w, void* slot) { fire_bool(w, algui_check_box_is_checked(w), slot); }
void ALG_CALL fire_switch(alg_widget w, void* slot) { fire_bool(w, algui_switch_is_on(w), slot); }
void ALG_CALL fire_f32(alg_widget w, float n, void* slot) { emit(w, slot, {real(n)}); }
void ALG_CALL fire_i32_i32(alg_widget w, int32_t a, int32_t b, void* slot) {
    emit(w, slot, {integer(a), integer(b)});
}
void ALG_CALL fire_expand(alg_widget w, int32_t index, int32_t expanded, void* slot) {
    emit(w, slot, {integer(index), boolean(expanded)});
}
void ALG_CALL fire_link(alg_widget w, int32_t index, const char* url, void* slot) {
    emit(w, slot, {integer(index), text(url)});
}
void ALG_CALL fire_date(alg_widget w, int32_t y, int32_t m, int32_t d, void* slot) {
    emit(w, slot, {integer(y), integer(m), integer(d)});
}
void ALG_CALL fire_color(alg_widget w, alg_color c, void* slot) {
    emit(w, slot, {integer(c.r), integer(c.g), integer(c.b), integer(c.a)});
}
void ALG_CALL fire_ip(alg_widget w, const int32_t* parts, void* slot) {
    if (parts) emit(w, slot, {integer(parts[0]), integer(parts[1]), integer(parts[2]), integer(parts[3])});
}
void ALG_CALL fire_cell_edit(alg_widget w, int32_t row, int32_t col, const char* value, void* slot) {
    emit(w, slot, {integer(row), integer(col), text(value)});
}
void ALG_CALL fire_i32_f32(alg_widget w, int32_t id, float x, void* slot) {
    emit(w, slot, {integer(id), real(x)});
}
int32_t ALG_CALL fire_tree_act(alg_widget w, int32_t id, void* slot) {
    const auto arg = integer(id);
    alg_event_value result{};
    if (!alg_widget_reflect_fire_event_ex(w, slot, &arg, 1, &result)) return 1; // 兼容旧的无返回值通知
    return result.i32 != 0;
}
int32_t ALG_CALL fire_number_delta(alg_widget w, int32_t* delta, void* slot) {
    if (!delta) return 0;
    const auto arg = integer(*delta);
    alg_event_value result{};
    return alg_widget_reflect_fire_event_ex(w, slot, &arg, 1, &result) && result.i32 != 0;
}

// ============================================================================
// 元数据构造辅助与共享枚举定义（"中文显示名=实际值|..."）
// ============================================================================

constexpr alg_prop_meta P(const char* key, const char* label, const char* explain,
                          alg_prop_kind kind, uint32_t flags = 0,
                          const char* def = nullptr, const char* choices = nullptr) {
    return {sizeof(alg_prop_meta), key, label, explain, static_cast<int32_t>(kind), flags, def, choices};
}

struct EventDecl {
    alg_event_meta meta;
    alg_event_signature signature;
};

constexpr EventDecl E(const char* key, const char* label, const char* explain) {
    return {{sizeof(alg_event_meta), key, label, explain}, {sizeof(alg_event_signature), nullptr, 0, ALG_EVENT_VOID}};
}

template<size_t N>
constexpr EventDecl E(const char* key, const char* label, const char* explain,
                      const alg_event_arg_meta (&args)[N], int32_t result = ALG_EVENT_VOID) {
    static_assert(N <= ALG_EVENT_MAX_ARGS);
    return {{sizeof(alg_event_meta), key, label, explain},
            {sizeof(alg_event_signature), args, static_cast<int32_t>(N), result}};
}

// Each declaration produces both an ABI-compatible metadata array and its signature array.
template<size_t N>
struct EventTable {
    alg_event_meta meta[N];
    alg_event_signature signatures[N];

    template<class... T>
    constexpr EventTable(T... event) : meta{event.meta...}, signatures{event.signature...} {}
};
template<class... T> EventTable(T...) -> EventTable<sizeof...(T)>;

constexpr uint32_t kDesign  = ALG_PROP_FLAG_DESIGN_ONLY;
constexpr uint32_t kStyle   = ALG_PROP_FLAG_STYLE;
constexpr uint32_t kGroup   = ALG_PROP_FLAG_GROUP_START;
constexpr uint32_t kSGroup  = ALG_PROP_FLAG_STYLE | ALG_PROP_FLAG_GROUP_START;
constexpr uint32_t kRO      = ALG_PROP_FLAG_READONLY;
constexpr uint32_t kROGroup = ALG_PROP_FLAG_READONLY | ALG_PROP_FLAG_GROUP_START;

constexpr char kChoicesLayout[]     = "自由定位=free|纵向排列=column|横向排列=row|网格布局=grid|锚点停靠=anchor";
constexpr char kChoicesJustify[]    = "起始=flex-start|居中=center|末尾=flex-end|两端分散=space-between|均匀分布=space-around";
constexpr char kChoicesAlignItems[] = "拉伸=stretch|起始=flex-start|居中=center|末尾=flex-end";
constexpr char kChoicesAlignSelf[]  = "自动=auto|拉伸=stretch|起始=flex-start|居中=center|末尾=flex-end";
constexpr char kChoicesFlexWrap[]   = "不换行=nowrap|换行=wrap";
constexpr char kChoicesHAlign[]     = "左对齐=left|居中=center|右对齐=right";
constexpr char kChoicesVAlign[]     = "顶对齐=top|居中=middle|底对齐=bottom";
constexpr char kChoicesWeight[]     = "常规=400|中等=500|粗体=700";
constexpr char kChoicesSwitchVar[]  = "标准胶囊=0|日夜切换=1";
constexpr char kChoicesOrient[]     = "横向=0|竖向=1";
constexpr char kChoicesImageFit[]   = "原尺寸=0|等比包含=1|等比铺满=2|拉伸铺满=3";
constexpr char kChoicesTabPlace[]   = "顶部=0|底部=1|左侧=2|右侧=3";
constexpr char kChoicesLineStyle[]  = "无边框=0|单实线=1|虚线=2|点线=3|点划线=4|等宽双线=6|外粗内细=7|外细内粗=8|三线=9";
constexpr char kChoicesDiagMode[]   = "单斜线=0|反斜线=1|双射线三区=2|三射线四区=3";
constexpr char kChoicesRulerUnit[]  = "像素(px)=0|毫米(mm)=1|厘米(cm)=2|英寸(in)=3|磅(pt)=4";
constexpr char kChoicesTabVar[]     = "滑动胶囊=0|文档卡片=1|扁平下划线=2|按钮式=3|平面按钮=4";
constexpr char kChoicesDateFmt[]    = "ISO(2026-01-15)=0|中文(2026年1月15日)=1|带星期=2|公历+农历=3";
constexpr char kChoicesRollMode[]   = "普通模式=0|Outlook模式=1";
constexpr char kChoicesListMode[]   = "报表表格=0|单列列表=1|大图标=2|平铺=3";
constexpr char kChoicesPieLabel[]   = "无标签=0|数值=1|百分比=2|数值与百分比=3";
constexpr char kChoicesSealShape[]  = "圆形=0|椭圆=1|矩形=2";
constexpr char kChoicesIconAlign[]  = "图标在左=0|图标在右=1|图标在上=2";

// ============================================================================
// 各控件专属反射适配器
// ============================================================================

// --- button ---
int32_t ALG_CALL button_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "click") == 0) { alg_widget_on_click(w, &fire_void, slot); return 1; }
    return 0;
}

// --- edit_box ---
int32_t ALG_CALL edit_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_edit_box_on_change(w, &fire_void, slot); return 1; }
    return 0;
}

// --- check_box ---
int32_t ALG_CALL check_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "checked") == 0) { algui_check_box_set_checked(w, to_bool(v) ? 1 : 0); return 1; }
    return 0;
}
int32_t ALG_CALL check_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "checked") == 0) return copy_str(algui_check_box_is_checked(w) ? "1" : "0", buf, cap);
    return -1;
}
int32_t ALG_CALL check_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0 || std::strcmp(ev, "click") == 0) {
        alg_widget_on_click(w, &fire_checked, slot);
        return 1;
    }
    return 0;
}

// --- switch ---
int32_t ALG_CALL switch_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") && std::strcmp(ev, "click")) return 0;
    alg_widget_on_click(w, &fire_switch, slot);
    return 1;
}
int32_t ALG_CALL switch_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "checked") == 0) { algui_switch_set_on(w, to_bool(v) ? 1 : 0); return 1; }
    if (std::strcmp(k, "style.switch-variant") == 0) {
        algui_switch_set_variant(w, to_int(v, 0));
        return 1;
    }
    return 0;
}
int32_t ALG_CALL switch_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "checked") == 0) return copy_str(algui_switch_is_on(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "style.switch-variant") == 0) {
        return copy_str(std::to_string(algui_switch_variant_of(w)), buf, cap);
    }
    return -1;
}

// --- radio ---
int32_t ALG_CALL radio_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "checked") == 0) { algui_radio_set_checked(w, to_bool(v) ? 1 : 0); return 1; }
    if (std::strcmp(k, "group") == 0) { algui_radio_set_group(w, to_int(v, 0)); return 1; }
    return 0;
}
int32_t ALG_CALL radio_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "checked") == 0) return copy_str(algui_radio_checked(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "group") == 0) return copy_str(std::to_string(algui_radio_group(w)), buf, cap);
    return -1;
}
int32_t ALG_CALL radio_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_radio_on_change(w, &fire_bool, slot); return 1; }
    return 0;
}

// --- progress_bar ---
int32_t ALG_CALL progress_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "value") == 0) { algui_progress_bar_set_progress(w, static_cast<float>(to_double(v, 0.0))); return 1; }
    return 0;
}
int32_t ALG_CALL progress_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "value") == 0) return copy_str(fmt_num(algui_progress_bar_progress(w)), buf, cap);
    return -1;
}

// --- slider ---
int32_t ALG_CALL slider_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "value") == 0) { algui_slider_set_value(w, static_cast<float>(to_double(v, 0.0))); return 1; }
    if (std::strcmp(k, "min") == 0) {
        const float hi = alg_widget_style_number(w, ALGUI_STYLE_SLIDER_MAX, 100.0f, ALG_STATE_NORMAL);
        algui_slider_set_range(w, static_cast<float>(to_double(v, 0.0)), hi);
        return 1;
    }
    if (std::strcmp(k, "max") == 0) {
        const float lo = alg_widget_style_number(w, ALGUI_STYLE_SLIDER_MIN, 0.0f, ALG_STATE_NORMAL);
        algui_slider_set_range(w, lo, static_cast<float>(to_double(v, 100.0)));
        return 1;
    }
    return 0;
}
int32_t ALG_CALL slider_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "value") == 0) return copy_str(fmt_num(algui_slider_value(w)), buf, cap);
    if (std::strcmp(k, "min") == 0) return copy_str(fmt_num(alg_widget_style_number(w, ALGUI_STYLE_SLIDER_MIN, 0.0f, ALG_STATE_NORMAL)), buf, cap);
    if (std::strcmp(k, "max") == 0) return copy_str(fmt_num(alg_widget_style_number(w, ALGUI_STYLE_SLIDER_MAX, 100.0f, ALG_STATE_NORMAL)), buf, cap);
    return -1;
}
int32_t ALG_CALL slider_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_slider_on_change(w, &fire_f32, slot); return 1; }
    return 0;
}

// --- combo_box ---
int32_t ALG_CALL combo_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "selected") == 0) { algui_combo_box_set_selected(w, to_int(v, -1)); return 1; }
    if (std::strcmp(k, "editable") == 0) { algui_combo_box_set_editable(w, to_bool(v) ? 1 : 0); return 1; }
    if (std::strcmp(k, "text") == 0) { algui_combo_box_set_text(w, v ? v : ""); return 1; }
    if (std::strcmp(k, "items") == 0) {
        algui_combo_box_set_model(w, nullptr);
        if (v) {
            for (const auto& item : split_list(v)) algui_combo_box_add_item(w, item.c_str());
        }
        return 1;
    }
    return 0;
}
int32_t ALG_CALL combo_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "selected") == 0) return copy_str(std::to_string(algui_combo_box_selected(w)), buf, cap);
    if (std::strcmp(k, "editable") == 0) return copy_str(algui_combo_box_editable(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "text") == 0) {
        char tmp[512] = {};
        const int32_t n = algui_combo_box_text(w, tmp, static_cast<int32_t>(sizeof(tmp)));
        return copy_str(n > 0 ? std::string_view(tmp, static_cast<size_t>(std::min<int32_t>(n, 511))) : std::string_view{}, buf, cap);
    }
    return -1;
}
int32_t ALG_CALL combo_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_combo_box_on_change(w, &fire_i32, slot); return 1; }
    return 0;
}

// --- number_box ---
int32_t ALG_CALL number_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "value") == 0) { algui_number_box_set(w, to_int(v, 0)); return 1; }
    if (std::strcmp(k, "min") == 0) { algui_number_box_set_range(w, to_int(v, 0), algui_number_box_max(w)); return 1; }
    if (std::strcmp(k, "max") == 0) { algui_number_box_set_range(w, algui_number_box_min(w), to_int(v, 100)); return 1; }
    if (std::strcmp(k, "step") == 0) { algui_number_box_set_step(w, to_int(v, 1)); return 1; }
    if (std::strcmp(k, "wrap") == 0) { algui_number_box_set_wrap(w, to_bool(v) ? 1 : 0); return 1; }
    return 0;
}
int32_t ALG_CALL number_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "value") == 0) return copy_str(std::to_string(algui_number_box_get(w)), buf, cap);
    if (std::strcmp(k, "min") == 0) return copy_str(std::to_string(algui_number_box_min(w)), buf, cap);
    if (std::strcmp(k, "max") == 0) return copy_str(std::to_string(algui_number_box_max(w)), buf, cap);
    if (std::strcmp(k, "step") == 0) return copy_str(std::to_string(algui_number_box_step(w)), buf, cap);
    if (std::strcmp(k, "wrap") == 0) return copy_str(algui_number_box_wrap(w) ? "1" : "0", buf, cap);
    return -1;
}
int32_t ALG_CALL number_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_number_box_on_change(w, &fire_i32, slot); return 1; }
    if (std::strcmp(ev, "delta") == 0) { algui_number_box_on_delta(w, &fire_number_delta, slot); return 1; }
    return 0;
}

// --- hyperlink ---
int32_t ALG_CALL hyperlink_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "text") == 0) { algui_hyperlink_set_text(w, v ? v : ""); return 1; }
    return 0;
}
int32_t ALG_CALL hyperlink_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "text") == 0) {
        const char* t = algui_hyperlink_text(w);
        return copy_str(t ? t : "", buf, cap);
    }
    return -1;
}
int32_t ALG_CALL hyperlink_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "activate") == 0 || std::strcmp(ev, "click") == 0) {
        algui_hyperlink_on_activate(w, &fire_link, slot);
        return 1;
    }
    return 0;
}

// --- image_view ---
int32_t ALG_CALL image_view_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "src") == 0) {
        alg_widget_set_style_string(w, "image-src", v ? v : "", ALG_STYLE_ANY_STATE);
        if (!v || !*v) { algui_image_view_set(w, 0); return 1; }
        alg_engine eng = alg_widget_engine(w);
        if (eng) {
            alg_image img = alg_image_load(eng, v);
            if (img) algui_image_view_set(w, img);
        }
        return 1;
    }
    if (std::strcmp(k, "index") == 0) { algui_image_view_set_index(w, to_int(v, 0)); return 1; }
    return 0;
}
int32_t ALG_CALL image_view_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "src") == 0) {
        const char* s = alg_widget_style_string(w, "image-src", "", ALG_STATE_NORMAL);
        return copy_str(s ? s : "", buf, cap);
    }
    if (std::strcmp(k, "index") == 0) return copy_str(std::to_string(algui_image_view_index(w)), buf, cap);
    return -1;
}
int32_t ALG_CALL image_view_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_image_view_on_change(w, &fire_i32, slot); return 1; }
    return 0;
}

// --- icon_button ---
int32_t ALG_CALL icon_btn_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "icon-align") == 0) { algui_icon_button_set_icon_align(w, to_int(v, 0)); return 1; }
    if (std::strcmp(k, "icon-size") == 0) { algui_icon_button_set_icon_size(w, static_cast<float>(to_double(v, 16.0))); return 1; }
    if (std::strcmp(k, "icon-gap") == 0) { algui_icon_button_set_gap(w, static_cast<float>(to_double(v, 6.0))); return 1; }
    if (std::strcmp(k, "src") == 0) {
        alg_widget_set_style_string(w, "icon-src", v ? v : "", ALG_STYLE_ANY_STATE);
        if (v && *v) {
            if (alg_engine eng = alg_widget_engine(w)) {
                if (alg_image img = alg_image_load(eng, v)) algui_icon_button_set_icon(w, img);
            }
        } else {
            algui_icon_button_set_icon(w, 0);
        }
        return 1;
    }
    return 0;
}
int32_t ALG_CALL icon_btn_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "src") == 0) {
        const char* s = alg_widget_style_string(w, "icon-src", "", ALG_STATE_NORMAL);
        return copy_str(s ? s : "", buf, cap);
    }
    return -1;
}

// --- split_button ---
int32_t ALG_CALL split_btn_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "text") == 0) { algui_split_button_set_text(w, v ? v : ""); return 1; }
    if (std::strcmp(k, "indicator-color") == 0) {
        alg_color c{59, 130, 246, 255};
        if (parse_color_simple(v, c)) algui_split_button_set_indicator(w, c, 0);
        return 1;
    }
    return 0;
}
int32_t ALG_CALL split_btn_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "click") == 0) { algui_split_button_on_click(w, &fire_void, slot); return 1; }
    if (std::strcmp(ev, "dropdown") == 0) { algui_split_button_on_dropdown(w, &fire_void, slot); return 1; }
    return 0;
}

// --- tab ---
int32_t ALG_CALL tab_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "selected") == 0) { algui_tab_set_selected(w, to_int(v, 0)); return 1; }
    if (std::strcmp(k, "page-titles") == 0) {
        while (algui_tab_count(w) > 0) algui_tab_close_page(w, algui_tab_count(w) - 1);
        if (v) {
            for (const auto& t : split_list(v)) algui_tab_add_page(w, t.c_str());
        }
        return 1;
    }
    return 0;
}
int32_t ALG_CALL tab_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "selected") == 0) return copy_str(std::to_string(algui_tab_selected(w)), buf, cap);
    if (std::strcmp(k, "page-titles") == 0) {
        std::string all;
        const int32_t n = algui_tab_count(w);
        for (int32_t i = 0; i < n; ++i) {
            if (i > 0) all.push_back('|');
            const char* t = algui_tab_page_title(w, i);
            if (t) all += t;
        }
        return copy_str(all, buf, cap);
    }
    return -1;
}
int32_t ALG_CALL tab_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_tab_on_change(w, &fire_i32, slot); return 1; }
    return 0;
}

// --- segmented ---
int32_t ALG_CALL segmented_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "selected") == 0) { algui_segmented_set_selected(w, to_int(v, 0)); return 1; }
    if (std::strcmp(k, "items") == 0) {
        if (v && algui_segmented_count(w) == 0) {
            for (const auto& it : split_list(v)) algui_segmented_add(w, it.c_str());
        }
        return 1;
    }
    return 0;
}
int32_t ALG_CALL segmented_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "selected") == 0) return copy_str(std::to_string(algui_segmented_selected(w)), buf, cap);
    return -1;
}
int32_t ALG_CALL segmented_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_segmented_on_change(w, &fire_i32, slot); return 1; }
    return 0;
}

// --- splitter ---
int32_t ALG_CALL splitter_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "orientation") == 0) { algui_splitter_set_orientation(w, to_int(v, 0)); return 1; }
    return 0;
}
int32_t ALG_CALL splitter_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "orientation") == 0) return copy_str(std::to_string(algui_splitter_orientation(w)), buf, cap);
    return -1;
}

// --- accordion ---
int32_t ALG_CALL accordion_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "items") == 0) {
        algui_accordion_clear(w);
        if (v) {
            for (const auto& it : split_list(v)) algui_accordion_add_group(w, it.c_str(), 0);
        }
        return 1;
    }
    if (std::strcmp(k, "selected") == 0) { algui_accordion_set_selected(w, to_int(v, 0)); return 1; }
    return 0;
}
int32_t ALG_CALL accordion_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "selected") == 0) return copy_str(std::to_string(algui_accordion_selected(w)), buf, cap);
    if (std::strcmp(k, "items") == 0) {
        std::string all;
        const int32_t n = algui_accordion_group_count(w);
        for (int32_t i = 0; i < n; ++i) {
            if (i > 0) all.push_back('|');
            if (const char* t = algui_accordion_title(w, i)) all += t;
        }
        return copy_str(all, buf, cap);
    }
    return -1;
}
int32_t ALG_CALL accordion_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_accordion_on_change(w, &fire_expand, slot); return 1; }
    return 0;
}

// --- roll_menu ---
int32_t ALG_CALL roll_menu_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "items") == 0) {
        algui_roll_menu_clear(w);
        if (v) {
            // 格式："分组1:项A,项B|分组2:项C,项D"
            for (const auto& grp : split_list(v, '|', '\n')) {
                const size_t colon = grp.find(':');
                const std::string title = (colon == std::string::npos) ? grp : grp.substr(0, colon);
                const int32_t gid = algui_roll_menu_add_group(w, title.c_str(), 1);
                if (gid > 0 && colon != std::string::npos) {
                    for (const auto& item : split_list(std::string_view(grp).substr(colon + 1), ',', '\0')) {
                        algui_roll_menu_add_item(w, gid, item.c_str());
                    }
                }
            }
        }
        return 1;
    }
    if (std::strcmp(k, "single-expand") == 0) { algui_roll_menu_set_single_expand(w, to_bool(v) ? 1 : 0); return 1; }
    if (std::strcmp(k, "layout-mode") == 0) { algui_roll_menu_set_layout_mode(w, to_int(v, 0)); return 1; }
    return 0;
}
int32_t ALG_CALL roll_menu_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "single-expand") == 0) return copy_str(algui_roll_menu_single_expand(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "layout-mode") == 0) return copy_str(std::to_string(algui_roll_menu_layout_mode(w)), buf, cap);
    if (std::strcmp(k, "selected") == 0) return copy_str(std::to_string(algui_roll_menu_selected_item(w)), buf, cap);
    return -1;
}
int32_t ALG_CALL roll_menu_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "select") == 0 || std::strcmp(ev, "change") == 0) {
        algui_roll_menu_on_item_select(w, &fire_i32_i32, slot);
        return 1;
    }
    if (std::strcmp(ev, "click") == 0) {
        algui_roll_menu_on_item_click(w, &fire_i32_i32, slot);
        return 1;
    }
    return 0;
}

// --- circle_progress ---
int32_t ALG_CALL circle_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "value") == 0) { algui_circle_progress_set(w, static_cast<float>(to_double(v, 0.0))); return 1; }
    if (std::strcmp(k, "range") == 0) { algui_circle_progress_set_range(w, static_cast<float>(to_double(v, 100.0))); return 1; }
    return 0;
}
int32_t ALG_CALL circle_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "value") == 0) return copy_str(fmt_num(algui_circle_progress_value(w)), buf, cap);
    if (std::strcmp(k, "range") == 0) return copy_str(fmt_num(algui_circle_progress_range(w)), buf, cap);
    return -1;
}

// --- date_box / lunar_date_box & calendar / lunar_calendar 共用农历属性读写 ---
bool lunar_read_solar(bool is_box, alg_widget w, int32_t& y, int32_t& m, int32_t& d) {
    const int32_t ok = is_box ? algui_date_box_date(w, &y, &m, &d) : algui_calendar_date(w, &y, &m, &d);
    if (ok) return true;
    return algui_date_today(&y, &m, &d) != 0;
}

void lunar_write_solar(bool is_box, alg_widget w, int32_t y, int32_t m, int32_t d) {
    if (is_box) {
        algui_date_box_set_date(w, y, m, d);
    } else {
        algui_calendar_set_view(w, y, m);
        algui_calendar_set_date(w, y, m, d);
    }
}

int32_t lunar_common_set(bool is_box, alg_widget w, const char* k, const char* v) {
    if (std::strcmp(k, "format-text") == 0) {
        if (is_box) algui_date_box_set_format_text(w, v ? v : "");
        else algui_calendar_set_format_text(w, v ? v : "");
        return 1;
    }
    const bool is_ly   = std::strcmp(k, "lunar-year") == 0;
    const bool is_lm   = std::strcmp(k, "lunar-month") == 0;
    const bool is_ld   = std::strcmp(k, "lunar-day") == 0;
    const bool is_leap = std::strcmp(k, "lunar-leap") == 0;
    if (!is_ly && !is_lm && !is_ld && !is_leap) return 0;

    int32_t sy = 2026, sm = 1, sd = 1;
    lunar_read_solar(is_box, w, sy, sm, sd);
    alg_lunar_date ld{};
    if (!algui_date_to_lunar(sy, sm, sd, &ld)) {
        ld.lunar_year = 2026;
        ld.lunar_month = 1;
        ld.lunar_day = 1;
        ld.is_leap = 0;
    }
    int32_t ly = ld.lunar_year;
    int32_t lm = ld.lunar_month;
    int32_t day = ld.lunar_day;
    int32_t leap = ld.is_leap;
    if (is_ly) {
        ly = std::clamp(to_int(v, ly), 1900, 2100);
        if (leap && algui_lunar_leap_month(ly) != lm) leap = 0;
    } else if (is_lm) {
        lm = std::clamp(to_int(v, lm), 1, 12);
        if (leap && algui_lunar_leap_month(ly) != lm) leap = 0;
    } else if (is_ld) {
        day = std::clamp(to_int(v, day), 1, 30);
    } else if (is_leap) {
        const int32_t want = to_bool(v) ? 1 : 0;
        leap = (want && algui_lunar_leap_month(ly) == lm) ? 1 : 0;
    }
    const int32_t max_d = algui_lunar_month_days(ly, lm, leap);
    if (max_d > 0) day = std::clamp(day, 1, max_d);
    int32_t oy = 0, om = 0, od = 0;
    if (algui_lunar_to_date(ly, lm, day, leap, &oy, &om, &od)) {
        lunar_write_solar(is_box, w, oy, om, od);
    }
    return 1;
}

int32_t lunar_common_get(bool is_box, alg_widget w, const char* k, char* buf, int32_t cap) {
    if (std::strcmp(k, "format-text") == 0) {
        char tmp[128] = {};
        const int32_t n = is_box
            ? algui_date_box_format_text(w, tmp, static_cast<int32_t>(sizeof(tmp)))
            : algui_calendar_format_text(w, tmp, static_cast<int32_t>(sizeof(tmp)));
        return copy_str(n > 0 ? std::string_view(tmp, static_cast<size_t>(std::min<int32_t>(n, 127))) : std::string_view{}, buf, cap);
    }
    int32_t sy = 0, sm = 0, sd = 0;
    const bool has = lunar_read_solar(is_box, w, sy, sm, sd);
    alg_lunar_date ld{};
    const bool ok = has && (algui_date_to_lunar(sy, sm, sd, &ld) != 0);
    if (std::strcmp(k, "lunar-year") == 0)       return copy_str(ok ? std::to_string(ld.lunar_year) : "0", buf, cap);
    if (std::strcmp(k, "lunar-month") == 0)      return copy_str(ok ? std::to_string(ld.lunar_month) : "0", buf, cap);
    if (std::strcmp(k, "lunar-day") == 0)        return copy_str(ok ? std::to_string(ld.lunar_day) : "0", buf, cap);
    if (std::strcmp(k, "lunar-leap") == 0)       return copy_str((ok && ld.is_leap) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "lunar-year-text") == 0)  return copy_str(ok ? ld.ganzhi_utf8 : "", buf, cap);
    if (std::strcmp(k, "lunar-month-text") == 0) return copy_str(ok ? ld.month_label_utf8 : "", buf, cap);
    if (std::strcmp(k, "lunar-day-text") == 0)   return copy_str(ok ? ld.lunar_day_utf8 : "", buf, cap);
    if (std::strcmp(k, "zodiac") == 0)           return copy_str(ok ? ld.zodiac_utf8 : "", buf, cap);
    if (std::strcmp(k, "solar-term") == 0)       return copy_str(ok ? ld.solar_term_utf8 : "", buf, cap);
    if (std::strcmp(k, "festival") == 0)         return copy_str(ok ? ld.festival_utf8 : "", buf, cap);
    if (std::strcmp(k, "weekday") == 0)          return copy_str(ok ? std::to_string(ld.weekday) : "0", buf, cap);
    if (std::strcmp(k, "lunar-month-days") == 0) return copy_str(ok ? std::to_string(ld.month_days) : "0", buf, cap);
    if (std::strcmp(k, "lunar-year-days") == 0)  return copy_str(ok ? std::to_string(ld.year_days) : "0", buf, cap);
    if (std::strcmp(k, "lunar-text") == 0)       return copy_str(ok ? ld.full_label_utf8 : "", buf, cap);
    return -1;
}

// --- date_box / lunar_date_box ---
int32_t ALG_CALL date_box_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "date") == 0) {
        int32_t y = 2026, m = 1, d = 1;
        if (parse_ymd(v, y, m, d)) algui_date_box_set_date(w, y, m, d);
        return 1;
    }
    if (std::strcmp(k, "format") == 0) { algui_date_box_set_format(w, to_int(v, 0)); return 1; }
    if (std::strcmp(k, "show-lunar") == 0) { algui_date_box_set_show_lunar(w, to_bool(v) ? 1 : 0); return 1; }
    return lunar_common_set(true, w, k, v);
}
int32_t ALG_CALL date_box_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "date") == 0) {
        int32_t y = 0, m = 0, d = 0;
        if (!algui_date_box_date(w, &y, &m, &d)) return copy_str("", buf, cap);
        char tmp[32];
        std::snprintf(tmp, sizeof(tmp), "%04d-%02d-%02d", y, m, d);
        return copy_str(tmp, buf, cap);
    }
    if (std::strcmp(k, "format") == 0) return copy_str(std::to_string(algui_date_box_format(w)), buf, cap);
    if (std::strcmp(k, "show-lunar") == 0) return copy_str(algui_date_box_show_lunar(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "text") == 0) {
        char tmp[128] = {};
        const int32_t n = algui_date_box_text(w, tmp, static_cast<int32_t>(sizeof(tmp)));
        return copy_str(n > 0 ? std::string_view(tmp, static_cast<size_t>(std::min<int32_t>(n, 127))) : std::string_view{}, buf, cap);
    }
    return lunar_common_get(true, w, k, buf, cap);
}
int32_t ALG_CALL date_box_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_date_box_on_change(w, &fire_date, slot); return 1; }
    return 0;
}

// --- calendar / lunar_calendar ---
int32_t ALG_CALL calendar_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "date") == 0) {
        int32_t y = 2026, m = 1, d = 1;
        if (parse_ymd(v, y, m, d)) {
            algui_calendar_set_view(w, y, m);
            algui_calendar_set_date(w, y, m, d);
        }
        return 1;
    }
    if (std::strcmp(k, "show-lunar") == 0) { algui_calendar_set_show_lunar(w, to_bool(v) ? 1 : 0); return 1; }
    return lunar_common_set(false, w, k, v);
}
int32_t ALG_CALL calendar_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "date") == 0) {
        int32_t y = 0, m = 0, d = 0;
        if (!algui_calendar_date(w, &y, &m, &d)) return copy_str("", buf, cap);
        char tmp[32];
        std::snprintf(tmp, sizeof(tmp), "%04d-%02d-%02d", y, m, d);
        return copy_str(tmp, buf, cap);
    }
    if (std::strcmp(k, "show-lunar") == 0) return copy_str(algui_calendar_show_lunar(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "text") == 0) {
        int32_t y = 0, m = 0, d = 0;
        if (!lunar_read_solar(false, w, y, m, d)) return copy_str("", buf, cap);
        char fmt[128] = {};
        algui_calendar_format_text(w, fmt, static_cast<int32_t>(sizeof(fmt)));
        char tmp[160] = {};
        const int32_t n = algui_date_format_lunar(y, m, d, fmt, tmp, static_cast<int32_t>(sizeof(tmp)));
        return copy_str(n > 0 ? std::string_view(tmp, static_cast<size_t>(std::min<int32_t>(n, 159))) : std::string_view{}, buf, cap);
    }
    return lunar_common_get(false, w, k, buf, cap);
}
int32_t ALG_CALL calendar_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_calendar_on_change(w, &fire_date, slot); return 1; }
    if (std::strcmp(ev, "activate") == 0) { algui_calendar_on_pick(w, &fire_date, slot); return 1; }
    return 0;
}

// --- hotkey_box ---
int32_t ALG_CALL hotkey_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "text") == 0) {
        char tmp[64] = {};
        const int32_t n = algui_hotkey_box_text(w, tmp, static_cast<int32_t>(sizeof(tmp)));
        return copy_str(n > 0 ? std::string_view(tmp, static_cast<size_t>(std::min<int32_t>(n, 63))) : std::string_view{}, buf, cap);
    }
    if (std::strcmp(k, "hotkey") == 0) return copy_str(std::to_string(algui_hotkey_box_hotkey(w)), buf, cap);
    return -1;
}
int32_t ALG_CALL hotkey_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_hotkey_box_on_change(w, &fire_i32_i32, slot); return 1; }
    return 0;
}

// --- ip_address ---
int32_t ALG_CALL ip_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "ip") == 0 || std::strcmp(k, "text") == 0) {
        if (!v || !*v) { algui_ip_address_clear(w); return 1; }
        int a = 0, b = 0, c = 0, d = 0;
        if (std::sscanf(v, "%d.%d.%d.%d", &a, &b, &c, &d) == 4) {
            int32_t arr[4] = {a, b, c, d};
            algui_ip_address_set(w, arr);
        }
        return 1;
    }
    return 0;
}
int32_t ALG_CALL ip_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "ip") == 0 || std::strcmp(k, "text") == 0) {
        int32_t arr[4] = {-1, -1, -1, -1};
        algui_ip_address_get(w, arr);
        if (algui_ip_address_is_blank(w)) return copy_str("", buf, cap);
        char tmp[32];
        std::snprintf(tmp, sizeof(tmp), "%d.%d.%d.%d", arr[0], arr[1], arr[2], arr[3]);
        return copy_str(tmp, buf, cap);
    }
    return -1;
}
int32_t ALG_CALL ip_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_ip_address_on_change(w, &fire_ip, slot); return 1; }
    return 0;
}

// --- color_picker ---
int32_t ALG_CALL color_picker_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "color") == 0) {
        alg_color c{};
        if (parse_color_simple(v, c)) algui_color_picker_set_color(w, c);
        return 1;
    }
    if (std::strcmp(k, "allow-none") == 0) { algui_color_picker_set_allow_none(w, to_bool(v) ? 1 : 0); return 1; }
    return 0;
}
int32_t ALG_CALL color_picker_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "color") == 0) {
        const alg_color c = algui_color_picker_color(w);
        char tmp[16];
        std::snprintf(tmp, sizeof(tmp), "#%02X%02X%02X", unsigned(c.r), unsigned(c.g), unsigned(c.b));
        return copy_str(tmp, buf, cap);
    }
    return -1;
}
int32_t ALG_CALL color_picker_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_color_picker_on_change(w, &fire_color, slot); return 1; }
    if (std::strcmp(ev, "commit") == 0) { algui_color_picker_on_commit(w, &fire_color, slot); return 1; }
    return 0;
}

// --- list_view (含电子表格网格/冻结列/自动填充柄/Tab连续录入/表格撤销扩展) ---
int32_t ALG_CALL list_view_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "view-mode") == 0) { algui_list_view_set_view_mode(w, to_int(v, 0)); return 1; }
    if (std::strcmp(k, "selected") == 0) { algui_list_view_set_selected(w, to_int(v, -1)); return 1; }
    if (std::strcmp(k, "cell-mode") == 0) { algui_list_view_set_cell_mode(w, to_bool(v) ? 1 : 0); return 1; }
    if (std::strcmp(k, "frozen-cols") == 0) { algui_list_view_set_frozen_columns(w, to_int(v, 0)); return 1; }
    if (std::strcmp(k, "fill-handle") == 0) { algui_list_view_set_fill_handle(w, to_bool(v) ? 1 : 0); return 1; }
    if (std::strcmp(k, "tab-enter-edit") == 0) { algui_list_view_set_tab_enter_edit(w, to_bool(v) ? 1 : 0); return 1; }
    if (std::strcmp(k, "undo-enabled") == 0) { algui_list_view_set_undo_enabled(w, to_bool(v) ? 1 : 0); return 1; }
    if (std::strcmp(k, "columns") == 0) {
        const auto cols = split_list(v ? v : "");
        if (!cols.empty()) {
            std::vector<std::string> names;
            std::vector<float> widths;
            names.reserve(cols.size());
            widths.reserve(cols.size());
            for (const auto& c : cols) {
                const size_t colon = c.rfind(':');
                float wpx = 0.0f;
                std::string title = c;
                if (colon != std::string::npos && colon + 1 < c.size()) {
                    char* end = nullptr;
                    const double parsed = std::strtod(c.c_str() + colon + 1, &end);
                    if (end && *end == '\0' && parsed > 0.0) {
                        title = c.substr(0, colon);
                        wpx = static_cast<float>(parsed);
                    }
                }
                names.push_back(std::move(title));
                widths.push_back(wpx);
            }
            std::vector<const char*> ptrs;
            ptrs.reserve(names.size());
            for (const auto& n : names) ptrs.push_back(n.c_str());
            algui_list_view_set_columns(w, widths.data(), ptrs.data(), static_cast<int32_t>(names.size()));
        }
        return 1;
    }
    if (std::strcmp(k, "items") == 0) {
        algui_list_view_clear_rows(w);
        if (v) {
            for (const auto& row : split_list(v, '|', '\n')) {
                const auto cells = split_list(row, ',', '\0');
                if (cells.empty()) continue;
                std::vector<const char*> ptrs;
                ptrs.reserve(cells.size());
                for (const auto& c : cells) ptrs.push_back(c.c_str());
                algui_list_view_add_row(w, ptrs.data(), static_cast<int32_t>(ptrs.size()));
            }
        }
        return 1;
    }
    if (std::strcmp(k, "show-checkbox") == 0) {
        algui_list_view_set_checkboxes(w, to_bool(v) ? 1 : 0);
        return 1;
    }
    if (std::strcmp(k, "checked-rows") == 0) {
        const int32_t n = algui_list_view_visible_count(w);
        for (int32_t i = 0; i < n; ++i) algui_list_view_set_row_checked(w, i, 0);
        if (v && *v) {
            for (const auto& tok : split_list(v, ',', '|')) {
                const int32_t idx = to_int(tok.c_str(), -1);
                if (idx >= 0) algui_list_view_set_row_checked(w, idx, 1);
            }
        }
        return 1;
    }
    return 0;
}
int32_t ALG_CALL list_view_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "view-mode") == 0) return copy_str(std::to_string(algui_list_view_view_mode(w)), buf, cap);
    if (std::strcmp(k, "selected") == 0) return copy_str(std::to_string(algui_list_view_selected(w)), buf, cap);
    if (std::strcmp(k, "cell-mode") == 0) return copy_str(algui_list_view_cell_mode(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "frozen-cols") == 0) return copy_str(std::to_string(algui_list_view_frozen_columns(w)), buf, cap);
    if (std::strcmp(k, "fill-handle") == 0) return copy_str(algui_list_view_fill_handle(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "tab-enter-edit") == 0) return copy_str(algui_list_view_tab_enter_edit(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "undo-enabled") == 0) return copy_str(algui_list_view_undo_enabled(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "show-checkbox") == 0) return copy_str(algui_list_view_checkboxes(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "checked-rows") == 0) {
        std::string out;
        const int32_t n = algui_list_view_visible_count(w);
        for (int32_t i = 0; i < n; ++i) {
            if (algui_list_view_row_checked(w, i)) {
                if (!out.empty()) out.push_back(',');
                out += std::to_string(i);
            }
        }
        return copy_str(out, buf, cap);
    }
    return -1;
}
int32_t ALG_CALL list_view_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "select") == 0 || std::strcmp(ev, "change") == 0) {
        algui_list_view_on_select(w, &fire_i32, slot);
        return 1;
    }
    if (std::strcmp(ev, "activate") == 0) {
        algui_list_view_on_activate(w, &fire_i32, slot);
        return 1;
    }
    if (std::strcmp(ev, "cell-edit") == 0) {
        algui_list_view_on_cell_edit(w, &fire_cell_edit, slot);
        return 1;
    }
    return 0;
}

// --- tree ---
int32_t ALG_CALL tree_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "selected") == 0) { algui_tree_set_selected(w, to_int(v, -1)); return 1; }
    return 0;
}
int32_t ALG_CALL tree_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "selected") == 0) return copy_str(std::to_string(algui_tree_selected(w)), buf, cap);
    return -1;
}
int32_t ALG_CALL tree_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "select") == 0 || std::strcmp(ev, "change") == 0) {
        algui_tree_on_select(w, &fire_i32, slot);
        return 1;
    }
    if (std::strcmp(ev, "activate") == 0) {
        algui_tree_on_activate(w, &fire_tree_act, slot);
        return 1;
    }
    return 0;
}

// --- rich_text ---
int32_t ALG_CALL rich_text_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "text") == 0) { algui_rich_text_set_text(w, v ? v : ""); return 1; }
    if (std::strcmp(k, "readonly") == 0) { algui_rich_text_set_readonly(w, to_bool(v) ? 1 : 0); return 1; }
    return 0;
}
int32_t ALG_CALL rich_text_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "text") == 0) {
        const char* t = algui_rich_text_get_text(w);
        return copy_str(t ? t : "", buf, cap);
    }
    if (std::strcmp(k, "readonly") == 0) return copy_str(algui_rich_text_readonly(w) ? "1" : "0", buf, cap);
    return -1;
}

// --- line_chart ---
int32_t ALG_CALL line_chart_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "values") == 0) {
        const auto pts = parse_floats(v ? v : "");
        algui_line_chart_set_values(w, pts.empty() ? nullptr : pts.data(), static_cast<int32_t>(pts.size()));
        return 1;
    }
    if (std::strcmp(k, "min") == 0) { algui_line_chart_set_range(w, static_cast<float>(to_double(v, 0.0)), algui_line_chart_max(w)); return 1; }
    if (std::strcmp(k, "max") == 0) { algui_line_chart_set_range(w, algui_line_chart_min(w), static_cast<float>(to_double(v, 100.0))); return 1; }
    if (std::strcmp(k, "show-points") == 0) { algui_line_chart_set_show_points(w, to_bool(v, true) ? 1 : 0); return 1; }
    return 0;
}
int32_t ALG_CALL line_chart_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "min") == 0) return copy_str(fmt_num(algui_line_chart_min(w)), buf, cap);
    if (std::strcmp(k, "max") == 0) return copy_str(fmt_num(algui_line_chart_max(w)), buf, cap);
    if (std::strcmp(k, "show-points") == 0) return copy_str(algui_line_chart_show_points(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "values") == 0) {
        std::string s;
        const int32_t n = algui_line_chart_count(w);
        for (int32_t i = 0; i < n; ++i) {
            if (i > 0) s.push_back(',');
            s += fmt_num(algui_line_chart_at(w, i));
        }
        return copy_str(s, buf, cap);
    }
    return -1;
}

// --- bar_chart ---
void rebuild_bar_chart(alg_widget w) {
    const char* cats_raw = alg_widget_style_string(w, "_bar-cats", "", ALG_STATE_NORMAL);
    const char* vals_raw = alg_widget_style_string(w, "_bar-vals", "", ALG_STATE_NORMAL);
    const auto cats = split_list(cats_raw ? cats_raw : "");
    const auto vals = parse_floats(vals_raw ? vals_raw : "");
    algui_bar_chart_clear(w);
    if (!cats.empty()) {
        std::vector<const char*> ptrs;
        ptrs.reserve(cats.size());
        for (const auto& c : cats) ptrs.push_back(c.c_str());
        algui_bar_chart_set_categories(w, ptrs.data(), static_cast<int32_t>(ptrs.size()));
    }
    if (!vals.empty()) {
        const alg_color c = alg_widget_style_color(w, "bar-color", {59, 130, 246, 255}, ALG_STATE_NORMAL);
        algui_bar_chart_add_series(w, "数据", vals.data(), static_cast<int32_t>(vals.size()), c);
    }
}
int32_t ALG_CALL bar_chart_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "categories") == 0) {
        alg_widget_set_style_string(w, "_bar-cats", v ? v : "", ALG_STYLE_ANY_STATE);
        rebuild_bar_chart(w);
        return 1;
    }
    if (std::strcmp(k, "values") == 0) {
        alg_widget_set_style_string(w, "_bar-vals", v ? v : "", ALG_STYLE_ANY_STATE);
        rebuild_bar_chart(w);
        return 1;
    }
    if (std::strcmp(k, "style.bar-color") == 0) {
        alg_color c{59, 130, 246, 255};
        if (parse_color_simple(v, c)) alg_widget_set_style_color_all(w, "bar-color", c);
        rebuild_bar_chart(w);
        return 1;
    }
    if (std::strcmp(k, "stacked") == 0) { algui_bar_chart_set_stacked(w, to_bool(v) ? 1 : 0); return 1; }
    if (std::strcmp(k, "depth-3d") == 0) { algui_bar_chart_set_depth_3d(w, static_cast<float>(to_double(v, 0.0))); return 1; }
    if (std::strcmp(k, "show-values") == 0) { algui_bar_chart_set_show_values(w, to_bool(v, true) ? 1 : 0); return 1; }
    if (std::strcmp(k, "show-legend") == 0) { algui_bar_chart_set_show_legend(w, to_bool(v, false) ? 1 : 0); return 1; }
    return 0;
}
int32_t ALG_CALL bar_chart_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "categories") == 0) {
        const char* s = alg_widget_style_string(w, "_bar-cats", "", ALG_STATE_NORMAL);
        return copy_str(s ? s : "", buf, cap);
    }
    if (std::strcmp(k, "values") == 0) {
        const char* s = alg_widget_style_string(w, "_bar-vals", "", ALG_STATE_NORMAL);
        return copy_str(s ? s : "", buf, cap);
    }
    return -1;
}

// --- pie_chart ---
int32_t ALG_CALL pie_chart_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "slices") == 0) {
        static const alg_color palette[] = {
            {59, 130, 246, 255}, {16, 185, 129, 255}, {245, 158, 11, 255},
            {239, 68, 68, 255},  {139, 92, 246, 255},  {6, 182, 212, 255}
        };
        algui_pie_chart_clear(w);
        size_t idx = 0;
        for (const auto& entry : split_list(v ? v : "")) {
            const size_t colon = entry.find(':');
            const std::string lbl = (colon == std::string::npos) ? entry : entry.substr(0, colon);
            const float val = (colon == std::string::npos) ? 10.0f : static_cast<float>(to_double(entry.c_str() + colon + 1, 10.0));
            algui_pie_chart_add_slice(w, lbl.c_str(), val, palette[idx % (sizeof(palette) / sizeof(palette[0]))]);
            ++idx;
        }
        return 1;
    }
    if (std::strcmp(k, "donut-ratio") == 0) { algui_pie_chart_set_donut_ratio(w, static_cast<float>(to_double(v, 0.0))); return 1; }
    if (std::strcmp(k, "depth-3d") == 0) { algui_pie_chart_set_depth_3d(w, static_cast<float>(to_double(v, 0.0))); return 1; }
    if (std::strcmp(k, "label-mode") == 0) { algui_pie_chart_set_label_mode(w, to_int(v, 2)); return 1; }
    if (std::strcmp(k, "show-legend") == 0) { algui_pie_chart_set_show_legend(w, to_bool(v, true) ? 1 : 0); return 1; }
    return 0;
}

// --- art_text ---
int32_t ALG_CALL art_text_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "text") == 0) { algui_art_text_set_text(w, v ? v : ""); return 1; }
    if (std::strcmp(k, "arc-span") == 0) { algui_art_text_set_arc_span(w, static_cast<float>(to_double(v, 0.0))); return 1; }
    return 0;
}

// --- seal_stamp ---
int32_t ALG_CALL seal_stamp_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "shape") == 0) { algui_seal_stamp_set_shape(w, to_int(v, 0)); return 1; }
    if (std::strcmp(k, "top-text") == 0) { algui_seal_stamp_set_top_text(w, v ? v : ""); return 1; }
    if (std::strcmp(k, "center-text") == 0) { algui_seal_stamp_set_center_text(w, v ? v : ""); return 1; }
    if (std::strcmp(k, "bottom-text") == 0) { algui_seal_stamp_set_bottom_text(w, v ? v : ""); return 1; }
    if (std::strcmp(k, "show-star") == 0) { algui_seal_stamp_set_show_star(w, to_bool(v, true) ? 1 : 0); return 1; }
    if (std::strcmp(k, "color") == 0) {
        alg_color c{214, 42, 42, 255};
        if (parse_color_simple(v, c)) algui_seal_stamp_set_color(w, c);
        return 1;
    }
    return 0;
}

// --- slash_table (工业级办公报表表格：复合边框 + 斜线表头 + 单元格底纹) ---
void rebuild_slash_table(alg_widget w) {
    const char* items_s = alg_widget_style_string(w, "_st-items", "", ALG_STATE_NORMAL);
    const char* dlab_s  = alg_widget_style_string(w, "_st-diag-labels", "部门|指标", ALG_STATE_NORMAL);
    const int32_t dmode = static_cast<int32_t>(alg_widget_style_number(w, "_st-diag-mode", 0.0f, ALG_STATE_NORMAL));
    const int32_t outer = static_cast<int32_t>(alg_widget_style_number(w, "_st-outer", float(ALGUI_LINE_DOUBLE_EQUAL), ALG_STATE_NORMAL));
    const int32_t grid  = static_cast<int32_t>(alg_widget_style_number(w, "_st-grid", float(ALGUI_LINE_SOLID), ALG_STATE_NORMAL));
    const char* col_s   = alg_widget_style_string(w, "_st-bcol", "#2A446C", ALG_STATE_NORMAL);
    alg_color bcol{42, 68, 108, 255};
    (void)parse_color_simple(col_s, bcol);

    const auto rows = split_list(items_s ? items_s : "", '|', '\n');
    std::vector<std::vector<std::string>> table;
    int32_t max_cols = 0;
    for (const auto& r : rows) {
        std::vector<std::string> cells;
        size_t pos = 0;
        std::string_view sv(r);
        while (pos <= sv.size()) {
            size_t sep = sv.find(',', pos);
            if (sep == std::string_view::npos) sep = sv.size();
            cells.emplace_back(trim_sv(sv.substr(pos, sep - pos)));
            if (sep == sv.size()) break;
            pos = sep + 1;
        }
        max_cols = std::max<int32_t>(max_cols, static_cast<int32_t>(cells.size()));
        table.push_back(std::move(cells));
    }
    const int32_t rc = std::max<int32_t>(2, static_cast<int32_t>(table.size()));
    const int32_t cc = std::max<int32_t>(2, max_cols);
    algui_slash_table_set_size(w, rc, cc);
    algui_slash_table_set_outer_border(w, outer, 1.4f, bcol);
    algui_slash_table_set_header_border(w, ALGUI_LINE_SOLID, 1.2f, bcol);
    algui_slash_table_set_grid_border(w, grid, 1.0f, alg_color{188, 200, 218, 255});

    for (int32_t r = 0; r < static_cast<int32_t>(table.size()); ++r) {
        for (int32_t c = 0; c < static_cast<int32_t>(table[static_cast<size_t>(r)].size()); ++c) {
            algui_slash_table_set_cell_text(w, r, c, table[static_cast<size_t>(r)][static_cast<size_t>(c)].c_str());
            if (r == 0 && c > 0) {
                algui_slash_table_set_cell_bg(w, r, c, alg_color{239, 245, 255, 255}, ALGUI_HATCH_NONE, alg_color{0, 0, 0, 0});
            }
        }
    }
    const auto dlabels = split_list(dlab_s ? dlab_s : "", '|', ',');
    if (!dlabels.empty()) {
        std::vector<const char*> ptrs;
        ptrs.reserve(dlabels.size());
        for (const auto& s : dlabels) ptrs.push_back(s.c_str());
        algui_slash_table_set_diagonal_header(w, dmode, ptrs.data(), static_cast<int32_t>(ptrs.size()));
    }
}
int32_t ALG_CALL slash_table_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "items") == 0) {
        alg_widget_set_style_string(w, "_st-items", v ? v : "", ALG_STATE_NORMAL);
        rebuild_slash_table(w);
        return 1;
    }
    if (std::strcmp(k, "diag-labels") == 0) {
        alg_widget_set_style_string(w, "_st-diag-labels", v ? v : "", ALG_STATE_NORMAL);
        rebuild_slash_table(w);
        return 1;
    }
    if (std::strcmp(k, "diag-mode") == 0) {
        alg_widget_set_style_number(w, "_st-diag-mode", static_cast<float>(to_int(v, 0)), ALG_STATE_NORMAL);
        rebuild_slash_table(w);
        return 1;
    }
    if (std::strcmp(k, "outer-border") == 0) {
        alg_widget_set_style_number(w, "_st-outer", static_cast<float>(to_int(v, ALGUI_LINE_DOUBLE_EQUAL)), ALG_STATE_NORMAL);
        rebuild_slash_table(w);
        return 1;
    }
    if (std::strcmp(k, "grid-border") == 0) {
        alg_widget_set_style_number(w, "_st-grid", static_cast<float>(to_int(v, ALGUI_LINE_SOLID)), ALG_STATE_NORMAL);
        rebuild_slash_table(w);
        return 1;
    }
    if (std::strcmp(k, "border-color") == 0) {
        alg_widget_set_style_string(w, "_st-bcol", v ? v : "#2A446C", ALG_STATE_NORMAL);
        rebuild_slash_table(w);
        return 1;
    }
    return 0;
}
int32_t ALG_CALL slash_table_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "items") == 0) return copy_str(alg_widget_style_string(w, "_st-items", "", ALG_STATE_NORMAL), buf, cap);
    if (std::strcmp(k, "diag-labels") == 0) return copy_str(alg_widget_style_string(w, "_st-diag-labels", "部门|指标", ALG_STATE_NORMAL), buf, cap);
    if (std::strcmp(k, "diag-mode") == 0) return copy_str(std::to_string(static_cast<int32_t>(alg_widget_style_number(w, "_st-diag-mode", 0.0f, ALG_STATE_NORMAL))), buf, cap);
    if (std::strcmp(k, "outer-border") == 0) return copy_str(std::to_string(static_cast<int32_t>(alg_widget_style_number(w, "_st-outer", float(ALGUI_LINE_DOUBLE_EQUAL), ALG_STATE_NORMAL))), buf, cap);
    if (std::strcmp(k, "grid-border") == 0) return copy_str(std::to_string(static_cast<int32_t>(alg_widget_style_number(w, "_st-grid", float(ALGUI_LINE_SOLID), ALG_STATE_NORMAL))), buf, cap);
    if (std::strcmp(k, "border-color") == 0) return copy_str(alg_widget_style_string(w, "_st-bcol", "#2A446C", ALG_STATE_NORMAL), buf, cap);
    return -1;
}

// --- vector_canvas (跨平台矢量画布 / 流程图编辑器) ---
int32_t parse_shape_kind(std::string_view name) {
    if (name == "rect") return ALGUI_SHAPE_RECT;
    if (name == "round_rect") return ALGUI_SHAPE_ROUND_RECT;
    if (name == "ellipse") return ALGUI_SHAPE_ELLIPSE;
    if (name == "diamond") return ALGUI_SHAPE_DIAMOND;
    if (name == "process") return ALGUI_SHAPE_FLOW_PROCESS;
    if (name == "document") return ALGUI_SHAPE_FLOW_DOCUMENT;
    if (name == "arrow") return ALGUI_SHAPE_ARROW_LINE;
    return ALGUI_SHAPE_ROUND_RECT;
}
int32_t ALG_CALL vector_canvas_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "show-grid") == 0) {
        const bool on = to_bool(v, true);
        const float step = alg_widget_style_number(w, "_vc-step", 20.0f, ALG_STATE_NORMAL);
        alg_widget_set_style_number(w, "_vc-grid", on ? 1.0f : 0.0f, ALG_STATE_NORMAL);
        algui_vector_canvas_set_show_grid(w, on ? 1 : 0, step);
        return 1;
    }
    if (std::strcmp(k, "grid-step") == 0) {
        const float step = static_cast<float>(std::max(4.0, to_double(v, 20.0)));
        const bool on = alg_widget_style_number(w, "_vc-grid", 1.0f, ALG_STATE_NORMAL) > 0.5f;
        alg_widget_set_style_number(w, "_vc-step", step, ALG_STATE_NORMAL);
        algui_vector_canvas_set_show_grid(w, on ? 1 : 0, step);
        return 1;
    }
    if (std::strcmp(k, "snap") == 0) {
        const bool on = to_bool(v, true);
        alg_widget_set_style_number(w, "_vc-snap", on ? 1.0f : 0.0f, ALG_STATE_NORMAL);
        algui_vector_canvas_set_snap(w, on ? 1 : 0, 6.0f);
        return 1;
    }
    if (std::strcmp(k, "shapes") == 0) {
        alg_widget_set_style_string(w, "_vc-shapes", v ? v : "", ALG_STATE_NORMAL);
        algui_vector_canvas_clear(w);
        if (v && *v) {
            // 格式："kind:x,y,w,h,label,#fill,#stroke|..."
            for (const auto& entry : split_list(v, '|', '\n')) {
                const size_t colon = entry.find(':');
                if (colon == std::string::npos) continue;
                const std::string kind_s = entry.substr(0, colon);
                const auto parts = split_list(std::string_view(entry).substr(colon + 1), ',', '\0');
                if (parts.size() < 4) continue;
                algui_vector_shape sh{};
                sh.kind = parse_shape_kind(kind_s);
                sh.bounds = {
                    static_cast<float>(to_double(parts[0].c_str(), 20.0)),
                    static_cast<float>(to_double(parts[1].c_str(), 20.0)),
                    static_cast<float>(to_double(parts[2].c_str(), 88.0)),
                    static_cast<float>(to_double(parts[3].c_str(), 44.0))
                };
                sh.fill = {219, 234, 254, 255};
                sh.stroke = {37, 99, 235, 255};
                sh.stroke_width = 1.8f;
                sh.line_style = ALGUI_LINE_SOLID;
                if (sh.kind == ALGUI_SHAPE_ARROW_LINE) sh.end_arrow = ALGUI_ARROW_TRIANGLE;
                if (parts.size() >= 5 && !parts[4].empty()) sh.label_utf8 = parts[4].c_str();
                if (parts.size() >= 6 && !parts[5].empty()) (void)parse_color_simple(parts[5].c_str(), sh.fill);
                if (parts.size() >= 7 && !parts[6].empty()) (void)parse_color_simple(parts[6].c_str(), sh.stroke);
                algui_vector_canvas_add_shape(w, &sh);
            }
        }
        return 1;
    }
    return 0;
}
int32_t ALG_CALL vector_canvas_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "show-grid") == 0) return copy_str(alg_widget_style_number(w, "_vc-grid", 1.0f, ALG_STATE_NORMAL) > 0.5f ? "1" : "0", buf, cap);
    if (std::strcmp(k, "grid-step") == 0) return copy_str(fmt_num(alg_widget_style_number(w, "_vc-step", 20.0f, ALG_STATE_NORMAL)), buf, cap);
    if (std::strcmp(k, "snap") == 0) return copy_str(alg_widget_style_number(w, "_vc-snap", 1.0f, ALG_STATE_NORMAL) > 0.5f ? "1" : "0", buf, cap);
    if (std::strcmp(k, "shapes") == 0) return copy_str(alg_widget_style_string(w, "_vc-shapes", "", ALG_STATE_NORMAL), buf, cap);
    return -1;
}
int32_t ALG_CALL vector_canvas_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_vector_canvas_on_change(w, &fire_i32, slot); return 1; }
    return 0;
}

// --- sheet_tabs (Excel 风格底部梯形工作表标签栏) ---
int32_t ALG_CALL sheet_tabs_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "tabs") == 0) {
        alg_widget_set_style_string(w, "_sh-tabs", v ? v : "", ALG_STATE_NORMAL);
        if (algui_sheet_tabs_count(w) == 0 && v && *v) {
            for (const auto& item : split_list(v, '|', '\n')) {
                const size_t colon = item.find(':');
                const std::string title = (colon == std::string::npos) ? item : item.substr(0, colon);
                alg_color accent{0, 0, 0, 0};
                if (colon != std::string::npos) (void)parse_color_simple(item.c_str() + colon + 1, accent);
                algui_sheet_tabs_add(w, title.c_str(), accent);
            }
        }
        return 1;
    }
    if (std::strcmp(k, "active") == 0) { algui_sheet_tabs_set_active(w, to_int(v, 0)); return 1; }
    if (std::strcmp(k, "split-ratio") == 0) {
        const float r = static_cast<float>(std::clamp(to_double(v, 0.62), 0.2, 0.9));
        alg_widget_set_style_number(w, "_sh-split", r, ALG_STATE_NORMAL);
        algui_sheet_tabs_set_split_ratio(w, r);
        return 1;
    }
    return 0;
}
int32_t ALG_CALL sheet_tabs_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "tabs") == 0) return copy_str(alg_widget_style_string(w, "_sh-tabs", "", ALG_STATE_NORMAL), buf, cap);
    if (std::strcmp(k, "active") == 0) return copy_str(std::to_string(algui_sheet_tabs_active(w)), buf, cap);
    if (std::strcmp(k, "split-ratio") == 0) return copy_str(fmt_num(alg_widget_style_number(w, "_sh-split", 0.62f, ALG_STATE_NORMAL)), buf, cap);
    return -1;
}
int32_t ALG_CALL sheet_tabs_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_sheet_tabs_on_change(w, &fire_i32, slot); return 1; }
    if (std::strcmp(ev, "add") == 0) { algui_sheet_tabs_on_add(w, &fire_void, slot); return 1; }
    return 0;
}

// --- ruler (自适应办公刻度标尺) ---
int32_t ALG_CALL ruler_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "orientation") == 0) {
        const int32_t o = to_int(v, 0);
        alg_widget_set_style_number(w, "_rl-orient", float(o), ALG_STATE_NORMAL);
        algui_ruler_set_orientation(w, o);
        return 1;
    }
    if (std::strcmp(k, "unit") == 0) {
        const int32_t u = to_int(v, 0);
        alg_widget_set_style_number(w, "_rl-unit", float(u), ALG_STATE_NORMAL);
        algui_ruler_set_unit(w, u);
        return 1;
    }
    if (std::strcmp(k, "scale") == 0) {
        const float s = static_cast<float>(std::clamp(to_double(v, 1.0), 0.1, 10.0));
        alg_widget_set_style_number(w, "_rl-scale", s, ALG_STATE_NORMAL);
        algui_ruler_set_scale(w, s);
        return 1;
    }
    if (std::strcmp(k, "origin") == 0) {
        const float o = static_cast<float>(to_double(v, 0.0));
        alg_widget_set_style_number(w, "_rl-origin", o, ALG_STATE_NORMAL);
        algui_ruler_set_origin(w, o);
        return 1;
    }
    if (std::strcmp(k, "cursor-pos") == 0) {
        const float p = static_cast<float>(to_double(v, -1.0));
        alg_widget_set_style_number(w, "_rl-cursor", p, ALG_STATE_NORMAL);
        algui_ruler_set_cursor_pos(w, p);
        return 1;
    }
    return 0;
}
int32_t ALG_CALL ruler_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "orientation") == 0) return copy_str(std::to_string(static_cast<int32_t>(alg_widget_style_number(w, "_rl-orient", 0.0f, ALG_STATE_NORMAL))), buf, cap);
    if (std::strcmp(k, "unit") == 0) return copy_str(std::to_string(static_cast<int32_t>(alg_widget_style_number(w, "_rl-unit", 0.0f, ALG_STATE_NORMAL))), buf, cap);
    if (std::strcmp(k, "scale") == 0) return copy_str(fmt_num(alg_widget_style_number(w, "_rl-scale", 1.0f, ALG_STATE_NORMAL)), buf, cap);
    if (std::strcmp(k, "origin") == 0) return copy_str(fmt_num(alg_widget_style_number(w, "_rl-origin", 0.0f, ALG_STATE_NORMAL)), buf, cap);
    if (std::strcmp(k, "cursor-pos") == 0) return copy_str(fmt_num(alg_widget_style_number(w, "_rl-cursor", -1.0f, ALG_STATE_NORMAL)), buf, cap);
    return -1;
}
int32_t ALG_CALL ruler_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_ruler_on_marker_change(w, &fire_i32_f32, slot); return 1; }
    return 0;
}

// --- scrollbar (独立横/竖跨平台滚动条) ---
int32_t ALG_CALL scrollbar_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "vertical") == 0) {
        const int vert = to_bool(v, true) ? 1 : 0;
        alg_widget_set_style_number(w, "_sb-vert", float(vert), ALG_STATE_NORMAL);
        algui_scrollbar_set_vertical(w, vert);
        return 1;
    }
    if (std::strcmp(k, "maximum") == 0 || std::strcmp(k, "page") == 0) {
        float mx = alg_widget_style_number(w, "_sb-max", 100.0f, ALG_STATE_NORMAL);
        float pg = alg_widget_style_number(w, "_sb-page", 25.0f, ALG_STATE_NORMAL);
        if (std::strcmp(k, "maximum") == 0) { mx = static_cast<float>(std::max(1.0, to_double(v, 100.0))); alg_widget_set_style_number(w, "_sb-max", mx, ALG_STATE_NORMAL); }
        else { pg = static_cast<float>(std::max(1.0, to_double(v, 25.0))); alg_widget_set_style_number(w, "_sb-page", pg, ALG_STATE_NORMAL); }
        algui_scrollbar_set_range(w, mx, pg, 8.0f);
        return 1;
    }
    if (std::strcmp(k, "value") == 0) { algui_scrollbar_set_value(w, static_cast<float>(to_double(v, 0.0))); return 1; }
    return 0;
}
int32_t ALG_CALL scrollbar_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "vertical") == 0) return copy_str(alg_widget_style_number(w, "_sb-vert", 1.0f, ALG_STATE_NORMAL) > 0.5f ? "1" : "0", buf, cap);
    if (std::strcmp(k, "maximum") == 0) return copy_str(fmt_num(alg_widget_style_number(w, "_sb-max", 100.0f, ALG_STATE_NORMAL)), buf, cap);
    if (std::strcmp(k, "page") == 0) return copy_str(fmt_num(alg_widget_style_number(w, "_sb-page", 25.0f, ALG_STATE_NORMAL)), buf, cap);
    if (std::strcmp(k, "value") == 0) return copy_str(fmt_num(algui_scrollbar_value(w)), buf, cap);
    return -1;
}
int32_t ALG_CALL scrollbar_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "change") == 0) { algui_scrollbar_on_change(w, &fire_f32, slot); return 1; }
    return 0;
}

// --- matrix_picker (所见即所得行列网格选择器) ---
int32_t ALG_CALL matrix_picker_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "rows") == 0 || std::strcmp(k, "cols") == 0 ||
        std::strcmp(k, "max-rows") == 0 || std::strcmp(k, "max-cols") == 0) {
        int32_t r  = static_cast<int32_t>(alg_widget_style_number(w, "_mp-r", 5.0f, ALG_STATE_NORMAL));
        int32_t c  = static_cast<int32_t>(alg_widget_style_number(w, "_mp-c", 6.0f, ALG_STATE_NORMAL));
        int32_t mr = static_cast<int32_t>(alg_widget_style_number(w, "_mp-mr", 10.0f, ALG_STATE_NORMAL));
        int32_t mc = static_cast<int32_t>(alg_widget_style_number(w, "_mp-mc", 10.0f, ALG_STATE_NORMAL));
        if (std::strcmp(k, "rows") == 0)     { r  = std::clamp(to_int(v, 5), 1, 20);  alg_widget_set_style_number(w, "_mp-r", float(r), ALG_STATE_NORMAL); }
        if (std::strcmp(k, "cols") == 0)     { c  = std::clamp(to_int(v, 6), 1, 20);  alg_widget_set_style_number(w, "_mp-c", float(c), ALG_STATE_NORMAL); }
        if (std::strcmp(k, "max-rows") == 0) { mr = std::clamp(to_int(v, 10), r, 24); alg_widget_set_style_number(w, "_mp-mr", float(mr), ALG_STATE_NORMAL); }
        if (std::strcmp(k, "max-cols") == 0) { mc = std::clamp(to_int(v, 10), c, 24); alg_widget_set_style_number(w, "_mp-mc", float(mc), ALG_STATE_NORMAL); }
        algui_matrix_picker_set_limits(w, r, c, mr, mc);
        return 1;
    }
    return 0;
}
int32_t ALG_CALL matrix_picker_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    int32_t r = 0, c = 0;
    algui_matrix_picker_get_selection(w, &r, &c);
    if (std::strcmp(k, "rows") == 0) return copy_str(std::to_string(r > 0 ? r : static_cast<int32_t>(alg_widget_style_number(w, "_mp-r", 5.0f, ALG_STATE_NORMAL))), buf, cap);
    if (std::strcmp(k, "cols") == 0) return copy_str(std::to_string(c > 0 ? c : static_cast<int32_t>(alg_widget_style_number(w, "_mp-c", 6.0f, ALG_STATE_NORMAL))), buf, cap);
    if (std::strcmp(k, "max-rows") == 0) return copy_str(std::to_string(static_cast<int32_t>(alg_widget_style_number(w, "_mp-mr", 10.0f, ALG_STATE_NORMAL))), buf, cap);
    if (std::strcmp(k, "max-cols") == 0) return copy_str(std::to_string(static_cast<int32_t>(alg_widget_style_number(w, "_mp-mc", 10.0f, ALG_STATE_NORMAL))), buf, cap);
    return -1;
}
int32_t ALG_CALL matrix_picker_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "pick") == 0 || std::strcmp(ev, "change") == 0) {
        algui_matrix_picker_on_pick(w, &fire_i32_i32, slot);
        return 1;
    }
    return 0;
}

// --- paint_box (通用自定义绘制画布) ---
int32_t ALG_CALL paint_box_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "text") == 0 || std::strcmp(k, "placeholder") == 0) {
        algui_paint_box_set_placeholder(w, v ? v : "");
        alg_widget_set_text(w, v ? v : "");
        return 1;
    }
    return 0;
}
int32_t ALG_CALL paint_box_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    if (std::strcmp(k, "text") == 0 || std::strcmp(k, "placeholder") == 0) {
        const char* t = alg_widget_get_text(w);
        return copy_str(t ? t : "", buf, cap);
    }
    return -1;
}
int32_t ALG_CALL paint_box_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "pointer_down") == 0 || std::strcmp(ev, "click") == 0) {
        algui_paint_box_set_event_cb(w, ALGUI_PBOX_PTR_DOWN, &fire_void, slot);
        return 1;
    }
    if (std::strcmp(ev, "pointer_up") == 0) {
        algui_paint_box_set_event_cb(w, ALGUI_PBOX_PTR_UP, &fire_void, slot);
        return 1;
    }
    if (std::strcmp(ev, "pointer_move") == 0) {
        algui_paint_box_set_event_cb(w, ALGUI_PBOX_PTR_MOVE, &fire_void, slot);
        return 1;
    }
    if (std::strcmp(ev, "pointer_leave") == 0) {
        algui_paint_box_set_event_cb(w, ALGUI_PBOX_PTR_LEAVE, &fire_void, slot);
        return 1;
    }
    if (std::strcmp(ev, "wheel") == 0) {
        algui_paint_box_set_event_cb(w, ALGUI_PBOX_PTR_WHEEL, &fire_void, slot);
        return 1;
    }
    if (std::strcmp(ev, "double_click") == 0) {
        algui_paint_box_set_event_cb(w, ALGUI_PBOX_PTR_DOUBLE_CLICK, &fire_void, slot);
        return 1;
    }
    if (std::strcmp(ev, "right_down") == 0) {
        algui_paint_box_set_event_cb(w, ALGUI_PBOX_PTR_RIGHT_DOWN, &fire_void, slot);
        return 1;
    }
    return 0;
}

// --- menu_bar (菜单栏) ---
void ALG_CALL menubar_refl_pick(alg_widget menu, int32_t item_id, void*) {
    const auto bar = alg_widget_parent(menu);
    auto* st = menu_bar_reflection(bar);
    if (!st) return;
    const int32_t base = st->id_base.contains(menu) ? st->id_base[menu] : 0;
    st->last_id = base + item_id;
    const char* raw = algui_menu_item_text(menu, item_id);
    st->last_text = raw ? raw : "";
    if (st->event_slot) fire_i32(bar, st->last_id, st->event_slot);
}
int32_t ALG_CALL menu_bar_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "items") != 0) return 0;
    auto* st = menu_bar_reflection(w);
    if (!st) return 0;
    st->spec = v ? v : "";
    algui_menu_bar_clear(w);
    for (alg_widget old_m : st->menus) {
        if (old_m) alg_widget_destroy(old_m);
    }
    st->menus.clear();
    st->id_base.clear();
    int32_t next_base = 1;
    const alg_rect zero_r{0.f, 0.f, 0.f, 0.f};
    for (const auto& group : split_list(st->spec, '|', '\n')) {
        const size_t colon = group.find(':');
        const std::string title = std::string(trim_sv(colon == std::string::npos ? std::string_view(group) : std::string_view(group).substr(0, colon)));
        if (title.empty()) continue;
        alg_widget menu = alg_widget_create_ex(w, ALGUI_CLASS_MENU, &zero_r);
        if (!menu) continue;
        st->menus.push_back(menu);
        st->id_base[menu] = next_base;
        int32_t count_in_menu = 0;
        if (colon != std::string::npos) {
            const std::string_view body = std::string_view(group).substr(colon + 1);
            for (const auto& item_raw : split_list(body, ',', '\0')) {
                if (item_raw == "-" || item_raw == "---") {
                    algui_menu_add_separator(menu, -1);
                    ++count_in_menu;
                    continue;
                }
                std::string label = item_raw;
                std::string shortcut;
                int32_t flags = 0;
                if (!label.empty() && label[0] == '*') {
                    flags |= ALGUI_MENU_ITEM_CHECK;
                    label.erase(label.begin());
                } else if (!label.empty() && label[0] == '!') {
                    flags |= ALGUI_MENU_ITEM_DISABLED;
                    label.erase(label.begin());
                }
                const size_t lp = label.rfind('(');
                if (lp != std::string::npos && label.back() == ')' && lp > 0) {
                    shortcut = label.substr(lp + 1, label.size() - lp - 2);
                    label = std::string(trim_sv(std::string_view(label).substr(0, lp)));
                }
                const int32_t iid = algui_menu_add_item(menu, -1, label.c_str(), flags);
                if (iid >= 0 && !shortcut.empty()) {
                    algui_menu_set_item_shortcut(menu, iid, shortcut.c_str());
                }
                ++count_in_menu;
            }
        }
        algui_menu_on_pick(menu, &menubar_refl_pick, nullptr);
        algui_menu_bar_add(w, title.c_str(), menu);
        next_base += std::max(count_in_menu, 1);
    }
    return 1;
}
int32_t ALG_CALL menu_bar_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    const auto* st = menu_bar_reflection(w);
    if (!st) return -1;
    if (std::strcmp(k, "items") == 0) return copy_str(st->spec, buf, cap);
    if (std::strcmp(k, "last-id") == 0) return copy_str(std::to_string(st->last_id), buf, cap);
    if (std::strcmp(k, "last-text") == 0) return copy_str(st->last_text, buf, cap);
    return -1;
}
int32_t ALG_CALL menu_bar_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "pick") == 0 || std::strcmp(ev, "click") == 0) {
        auto* st = menu_bar_reflection(w);
        if (!st) return 0;
        st->event_slot = slot;
        for (alg_widget m : st->menus) {
            if (m) algui_menu_on_pick(m, &menubar_refl_pick, nullptr);
        }
        return 1;
    }
    return 0;
}

// --- toolbar (工具条) ---
void ALG_CALL toolbar_refl_cmd(alg_widget w, int32_t cmd, void*) {
    auto* st = bar_reflection(w);
    if (!st) return;
    st->last_cmd = cmd;
    auto it = st->cmd_text.find(cmd);
    st->last_text = (it != st->cmd_text.end()) ? it->second : "";
    if (st->event_slot) fire_i32(w, cmd, st->event_slot);
}
int32_t ALG_CALL toolbar_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "items") != 0) return 0;
    auto* st = bar_reflection(w);
    if (!st) return 0;
    st->spec = v ? v : "";
    st->cmd_text.clear();
    algui_toolbar_clear(w);
    int32_t cmd = 1;
    for (const auto& tok : split_list(st->spec, '|', '\n')) {
        if (tok == "-" || tok == "---") {
            algui_toolbar_add_separator(w);
        } else if (tok == ">") {
            algui_toolbar_add_spacer(w, 0.0f);
        } else {
            bool checkable = false;
            std::string label = tok;
            if (!label.empty() && label[0] == '*') {
                checkable = true;
                label.erase(label.begin());
            }
            const int32_t idx = algui_toolbar_add_item(w, 0, label.c_str(), cmd);
            if (idx >= 0 && checkable) {
                algui_toolbar_set_item_flags(w, idx, ALGUI_TOOL_ITEM_CHECKABLE);
            }
            st->cmd_text[cmd] = label;
            ++cmd;
        }
    }
    algui_toolbar_on_command(w, &toolbar_refl_cmd, nullptr);
    return 1;
}
int32_t ALG_CALL toolbar_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    const auto* st = bar_reflection(w);
    if (!st) return -1;
    if (std::strcmp(k, "items") == 0) return copy_str(st->spec, buf, cap);
    if (std::strcmp(k, "last-command") == 0) return copy_str(std::to_string(st->last_cmd), buf, cap);
    if (std::strcmp(k, "last-text") == 0) return copy_str(st->last_text, buf, cap);
    return -1;
}
int32_t ALG_CALL toolbar_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "command") == 0 || std::strcmp(ev, "click") == 0) {
        auto* st = bar_reflection(w);
        if (!st) return 0;
        st->event_slot = slot;
        algui_toolbar_on_command(w, &toolbar_refl_cmd, nullptr);
        return 1;
    }
    return 0;
}

// --- status_bar (状态条) ---
void ALG_CALL statusbar_refl_click(alg_widget w, int32_t panel_idx, int32_t click_kind, void*) {
    auto* st = bar_reflection(w);
    if (!st) return;
    st->last_panel = panel_idx;
    if (st->event_slot) fire_i32_i32(w, panel_idx, click_kind, st->event_slot);
}
int32_t ALG_CALL status_bar_set(alg_widget w, const char* k, const char* v, void*) {
    if (std::strcmp(k, "panels") == 0) {
        auto* st = bar_reflection(w);
        if (!st) return 0;
        st->spec = v ? v : "";
        algui_status_bar_clear(w);
        for (const auto& tok : split_list(st->spec, '|', '\n')) {
            const size_t colon = tok.rfind(':');
            std::string label = tok;
            float width = 0.0f;
            if (colon != std::string::npos && colon + 1 < tok.size()) {
                char* end = nullptr;
                const float parsed = std::strtof(tok.c_str() + colon + 1, &end);
                if (end != tok.c_str() + colon + 1 && *end == '\0' && std::isfinite(parsed)) {
                    label = std::string(trim_sv(std::string_view(tok).substr(0, colon)));
                    width = parsed;
                }
            }
            if (width > 0.0f) algui_status_bar_add_panel(w, label.c_str(), width);
            else algui_status_bar_add_spring(w, label.c_str());
        }
        algui_status_bar_on_click(w, &statusbar_refl_click, nullptr);
        return 1;
    }
    if (std::strcmp(k, "simple-mode") == 0) { algui_status_bar_set_simple(w, to_bool(v) ? 1 : 0); return 1; }
    if (std::strcmp(k, "simple-text") == 0) { algui_status_bar_set_simple_text(w, v ? v : ""); return 1; }
    return 0;
}
int32_t ALG_CALL status_bar_get(alg_widget w, const char* k, char* buf, int32_t cap, void*) {
    const auto* st = bar_reflection(w);
    if (!st) return -1;
    if (std::strcmp(k, "panels") == 0) return copy_str(st->spec, buf, cap);
    if (std::strcmp(k, "simple-mode") == 0) return copy_str(algui_status_bar_is_simple(w) ? "1" : "0", buf, cap);
    if (std::strcmp(k, "simple-text") == 0) {
        const char* t = algui_status_bar_simple_text(w);
        return copy_str(t ? t : "", buf, cap);
    }
    if (std::strcmp(k, "last-panel") == 0) return copy_str(std::to_string(st->last_panel), buf, cap);
    return -1;
}
int32_t ALG_CALL status_bar_bind(alg_widget w, const char* ev, void* slot, void*) {
    if (std::strcmp(ev, "click") == 0) {
        auto* st = bar_reflection(w);
        if (!st) return 0;
        st->event_slot = slot;
        algui_status_bar_on_click(w, &statusbar_refl_click, nullptr);
        return 1;
    }
    return 0;
}

// ============================================================================
// 全部内置组件属性表与事件表（索引 0..12 与既有全平台工程 100% 对齐）
// ============================================================================

constexpr alg_prop_meta kContainerProps[] = {
    P("name",                   "名称",     "用于代码引用与事件绑定的唯一组件名",                       ALG_PROP_TEXT,   kDesign),
    P("class",                  "样式类",   "匹配 CSS 选择器的类名（多个以空格分隔）",                   ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "组件是否可见",                                           ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",     "组件是否响应交互",                                       ALG_PROP_BOOL,   0,       "1"),
    P("layout",                 "布局方式", "子组件排布方式：自由定位 / 纵向 / 横向 / 网格 / 锚点",       ALG_PROP_CHOICE, kDesign | kGroup, "free", kChoicesLayout),
    P("style.gap",              "子项间距", "流式或网格布局中相邻子项之间的像素间距",                     ALG_PROP_INT,    kStyle),
    P("style.padding",          "内边距",   "容器内部四周留白（如 12 或 8 16）",                        ALG_PROP_TEXT,   kStyle),
    P("style.justify-content",  "主轴对齐", "子项沿主轴方向的对齐方式",                                 ALG_PROP_CHOICE, kStyle,  nullptr, kChoicesJustify),
    P("style.align-items",      "交叉对齐", "子项沿交叉轴方向的对齐方式",                               ALG_PROP_CHOICE, kStyle,  nullptr, kChoicesAlignItems),
    P("style.flex-wrap",        "允许换行", "子项超出主轴长度时是否折行",                               ALG_PROP_CHOICE, kStyle,  nullptr, kChoicesFlexWrap),
    P("style.grid-columns",     "网格列数", "网格布局每行列数",                                       ALG_PROP_INT,    kStyle),
    P("style.background-color", "背景颜色", "内联背景色（选默认可继承 CSS 样式表）",                     ALG_PROP_COLOR,  kSGroup, "#FFFFFF"),
    P("style.border-color",     "边框颜色", "边框颜色（选默认可继承 CSS）",                             ALG_PROP_COLOR,  kStyle,  "#D1DAE8"),
    P("style.border-width",     "边框宽度", "边框线条宽度（像素）",                                    ALG_PROP_INT,    kStyle,  "1"),
    P("style.border-radius",    "圆角半径", "四角圆角半径（像素）",                                    ALG_PROP_INT,    kStyle,  "8"),
    P("style.flex-grow",        "弹性占比", "在父级行/列容器中的弹性拉伸权重（0=固定）",                  ALG_PROP_DOUBLE, kSGroup),
    P("style.align-self",       "自身对齐", "在父级弹性容器中的独立对齐方式",                            ALG_PROP_CHOICE, kStyle,  nullptr, kChoicesAlignSelf),
    P("style.margin",           "外边距",   "组件外部留白（像素）",                                    ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kLabelProps[] = {
    P("name",                   "名称",     "用于代码引用的唯一组件名",                                 ALG_PROP_TEXT,   kDesign),
    P("text",                   "标题",     "标签显示的文本内容",                                      ALG_PROP_TEXT,   0,       "$NAME"),
    P("class",                  "样式类",   "匹配 CSS 规则的类名",                                    ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "组件是否可见",                                           ALG_PROP_BOOL,   0,       "1"),
    P("align",                  "水平对齐", "文本水平对齐方式",                                       ALG_PROP_CHOICE, kGroup,  nullptr, kChoicesHAlign),
    P("valign",                 "垂直对齐", "文本垂直对齐方式",                                       ALG_PROP_CHOICE, 0,       nullptr, kChoicesVAlign),
    P("wrap",                   "自动换行", "文本超宽时是否自动折行",                                  ALG_PROP_BOOL),
    P("style.color",            "文字颜色", "内联文字颜色（默认继承 CSS）",                             ALG_PROP_COLOR,  kSGroup),
    P("style.background-color", "背景颜色", "内联背景色（默认继承 CSS）",                               ALG_PROP_COLOR,  kStyle),
    P("style.font-size",        "字号",     "字体大小（像素）",                                       ALG_PROP_INT,    kStyle),
    P("style.font-weight",      "字重",     "字体粗细",                                              ALG_PROP_CHOICE, kStyle,  nullptr, kChoicesWeight),
    P("style.border-radius",    "圆角半径", "背景圆角半径（像素）",                                    ALG_PROP_INT,    kStyle),
    P("style.flex-grow",        "弹性占比", "在父级行/列容器中的弹性权重",                              ALG_PROP_DOUBLE, kSGroup),
    P("style.align-self",       "自身对齐", "在父级弹性容器中的对齐方式",                               ALG_PROP_CHOICE, kStyle,  nullptr, kChoicesAlignSelf),
    P("style.margin",           "外边距",   "外边距（像素）",                                         ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kButtonProps[] = {
    P("name",                   "名称",       "用于代码引用与事件绑定的唯一组件名",                     ALG_PROP_TEXT,   kDesign),
    P("text",                   "标题",       "按钮显示的文字",                                       ALG_PROP_TEXT,   0,       "$NAME"),
    P("class",                  "样式类",     "匹配 CSS 规则的类名（如 primary）",                     ALG_PROP_TEXT,   kDesign, "primary"),
    P("onClick",                "单击子程序", "被单击时调用的无参数子程序名",                           ALG_PROP_TEXT,   kDesign),
    P("checked",                "选中",       "按钮选中状态",                                         ALG_PROP_BOOL),
    P("visible",                "可视",       "组件是否可见",                                         ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",       "组件是否可点击",                                       ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色",   "按钮背景色（默认继承 CSS）",                             ALG_PROP_COLOR,  kSGroup),
    P("style.color",            "文字颜色",   "按钮文字颜色（默认继承 CSS）",                           ALG_PROP_COLOR,  kStyle),
    P("style.border-color",     "边框颜色",   "按钮边框颜色",                                         ALG_PROP_COLOR,  kStyle),
    P("style.border-radius",    "圆角半径",   "圆角半径（像素）",                                     ALG_PROP_INT,    kStyle),
    P("style.font-size",        "字号",       "字体大小（像素）",                                     ALG_PROP_INT,    kStyle),
    P("style.flex-grow",        "弹性占比",   "在父级行/列容器中的弹性权重",                            ALG_PROP_DOUBLE, kSGroup),
    P("style.align-self",       "自身对齐",   "在父级弹性容器中的对齐方式",                             ALG_PROP_CHOICE, kStyle,  nullptr, kChoicesAlignSelf),
    P("style.margin",           "外边距",     "外边距（像素）",                                       ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kEditProps[] = {
    P("name",                   "名称",       "用于代码引用的唯一组件名",                               ALG_PROP_TEXT,   kDesign),
    P("text",                   "内容",       "编辑框当前文本内容",                                    ALG_PROP_TEXT,   0,       ""),
    P("class",                  "样式类",     "匹配 CSS 规则的类名",                                  ALG_PROP_TEXT,   kDesign),
    P("style.placeholder",      "提示文本",   "内容为空时显示的占位提示",                               ALG_PROP_TEXT,   kStyle,  "请输入..."),
    P("style.readonly",         "只读",       "是否禁止用户编辑",                                     ALG_PROP_BOOL,   kStyle),
    P("style.password",         "密码遮盖",   "是否以掩码显示输入内容",                                 ALG_PROP_BOOL,   kStyle),
    P("style.multiline",        "多行输入",   "是否允许多行文本输入",                                  ALG_PROP_BOOL,   kStyle),
    P("style.word-wrap",        "自动换行",   "多行模式下超宽自动换行",                                 ALG_PROP_BOOL,   kStyle),
    P("style.search-mode",      "搜索框样式", "显示放大镜图标与一键清空按钮",                            ALG_PROP_BOOL,   kStyle),
    P("style.max-length",       "最大长度",   "允许输入的最大字符数（0=不限）",                         ALG_PROP_INT,    kStyle),
    P("visible",                "可视",       "组件是否可见",                                         ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",       "组件是否可用",                                         ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色",   "编辑框底色",                                           ALG_PROP_COLOR,  kSGroup),
    P("style.color",            "文字颜色",   "文字颜色",                                             ALG_PROP_COLOR,  kStyle),
    P("style.border-color",     "边框颜色",   "边框颜色",                                             ALG_PROP_COLOR,  kStyle),
    P("style.border-radius",    "圆角半径",   "圆角半径（像素）",                                     ALG_PROP_INT,    kStyle),
    P("style.font-size",        "字号",       "字体大小（像素）",                                     ALG_PROP_INT,    kStyle),
    P("style.flex-grow",        "弹性占比",   "在父级行/列容器中的弹性权重",                            ALG_PROP_DOUBLE, kSGroup),
    P("style.align-self",       "自身对齐",   "在父级弹性容器中的对齐方式",                             ALG_PROP_CHOICE, kStyle,  nullptr, kChoicesAlignSelf),
    P("style.margin",           "外边距",     "外边距（像素）",                                       ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kCheckProps[] = {
    P("name",              "名称",     "用于代码引用的唯一组件名",           ALG_PROP_TEXT,   kDesign),
    P("text",              "标题",     "选择框旁显示的说明文字",             ALG_PROP_TEXT,   0,       "$NAME"),
    P("checked",           "选中",     "是否勾选",                          ALG_PROP_BOOL,   0,       "0"),
    P("class",             "样式类",   "匹配 CSS 规则的类名",               ALG_PROP_TEXT,   kDesign),
    P("visible",           "可视",     "组件是否可见",                      ALG_PROP_BOOL,   0,       "1"),
    P("enabled",           "可用",     "组件是否可用",                      ALG_PROP_BOOL,   0,       "1"),
    P("style.check-color", "勾选颜色", "勾号与选中填充颜色",                ALG_PROP_COLOR,  kSGroup),
    P("style.color",       "文字颜色", "文字颜色",                          ALG_PROP_COLOR,  kStyle),
    P("style.font-size",   "字号",     "字体大小（像素）",                   ALG_PROP_INT,    kStyle),
    P("style.flex-grow",   "弹性占比", "在父级行/列容器中的弹性权重",         ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",      "外边距",   "外边距（像素）",                     ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kSwitchProps[] = {
    P("name",                   "名称",     "用于代码引用的唯一组件名",                  ALG_PROP_TEXT,   kDesign),
    P("checked",                "选中",     "开关开启状态",                             ALG_PROP_BOOL,   0,       "1"),
    P("style.switch-variant",   "开关形态", "标准胶囊或日夜切换动画开关",                ALG_PROP_CHOICE, kStyle,  "0",     kChoicesSwitchVar),
    P("class",                  "样式类",   "匹配 CSS 规则的类名",                      ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "组件是否可见",                             ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",     "组件是否可用",                             ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色", "轨道背景色",                               ALG_PROP_COLOR,  kSGroup),
    P("style.thumb-color",      "滑块颜色", "圆形滑块颜色",                             ALG_PROP_COLOR,  kStyle),
    P("style.flex-grow",        "弹性占比", "在父级行/列容器中的弹性权重",                ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",           "外边距",   "外边距（像素）",                           ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kRadioProps[] = {
    P("name",              "名称",     "用于代码引用的唯一组件名",               ALG_PROP_TEXT,   kDesign),
    P("text",              "标题",     "单选框旁显示的文字",                     ALG_PROP_TEXT,   0,       "$NAME"),
    P("checked",           "选中",     "是否选中",                              ALG_PROP_BOOL,   0,       "0"),
    P("group",             "分组号",   "同组互斥编号（0=按父容器自动分组）",      ALG_PROP_INT,    0,       "0"),
    P("class",             "样式类",   "匹配 CSS 规则的类名",                   ALG_PROP_TEXT,   kDesign),
    P("visible",           "可视",     "组件是否可见",                          ALG_PROP_BOOL,   0,       "1"),
    P("enabled",           "可用",     "组件是否可用",                          ALG_PROP_BOOL,   0,       "1"),
    P("style.check-color", "勾选颜色", "选中圆点颜色",                          ALG_PROP_COLOR,  kSGroup),
    P("style.color",       "文字颜色", "文字颜色",                              ALG_PROP_COLOR,  kStyle),
    P("style.font-size",   "字号",     "字体大小（像素）",                       ALG_PROP_INT,    kStyle),
    P("style.flex-grow",   "弹性占比", "在父级行/列容器中的弹性权重",             ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",      "外边距",   "外边距（像素）",                         ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kProgressProps[] = {
    P("name",                   "名称",       "用于代码引用的唯一组件名",       ALG_PROP_TEXT,   kDesign),
    P("value",                  "当前值",     "当前进度（0.0 到 1.0）",         ALG_PROP_DOUBLE, 0,       "0.65"),
    P("style.progress-text",    "显示百分比", "是否在进度条上绘制百分比文字",     ALG_PROP_BOOL,   kStyle,  "1"),
    P("class",                  "样式类",     "匹配 CSS 规则的类名",           ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",       "组件是否可见",                  ALG_PROP_BOOL,   0,       "1"),
    P("style.progress-color",   "进度颜色",   "已完成进度的填充颜色",           ALG_PROP_COLOR,  kSGroup),
    P("style.background-color", "背景颜色",   "轨道底色",                      ALG_PROP_COLOR,  kStyle),
    P("style.border-radius",    "圆角半径",   "圆角半径（像素）",               ALG_PROP_INT,    kStyle),
    P("style.flex-grow",        "弹性占比",   "在父级行/列容器中的弹性权重",     ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",           "外边距",     "外边距（像素）",                 ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kSliderProps[] = {
    P("name",                 "名称",       "用于代码引用的唯一组件名",       ALG_PROP_TEXT,   kDesign),
    P("value",                "当前值",     "滑块当前位置数值",               ALG_PROP_DOUBLE, 0,       "50"),
    P("min",                  "最小值",     "滑块范围下界",                   ALG_PROP_DOUBLE, 0,       "0"),
    P("max",                  "最大值",     "滑块范围上界",                   ALG_PROP_DOUBLE, 0,       "100"),
    P("style.slider-step",    "步进值",     "键盘微调步长",                   ALG_PROP_DOUBLE, kStyle),
    P("style.orientation",    "方向",       "横向或竖向滑块",                 ALG_PROP_CHOICE, kStyle,  "0",     kChoicesOrient),
    P("class",                "样式类",     "匹配 CSS 规则的类名",           ALG_PROP_TEXT,   kDesign),
    P("visible",              "可视",       "组件是否可见",                  ALG_PROP_BOOL,   0,       "1"),
    P("enabled",              "可用",       "组件是否可拖动",                ALG_PROP_BOOL,   0,       "1"),
    P("style.progress-color", "轨道高亮色", "已滑过轨道颜色",                ALG_PROP_COLOR,  kSGroup),
    P("style.thumb-color",    "滑块颜色",   "手柄圆点颜色",                  ALG_PROP_COLOR,  kStyle),
    P("style.flex-grow",      "弹性占比",   "在父级行/列容器中的弹性权重",     ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",         "外边距",     "外边距（像素）",                 ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kComboProps[] = {
    P("name",                    "名称",       "用于代码引用的唯一组件名",             ALG_PROP_TEXT,        kDesign),
    P("selected",                "现行选中项", "当前选中的列表项索引（-1=未选）",       ALG_PROP_INT,         0,       "0"),
    P("editable",                "可编辑",     "是否允许直接输入文本",                ALG_PROP_BOOL,        0,       "0"),
    P("items",                   "列表项",     "下拉选项列表（多项以 | 或换行分隔）",   ALG_PROP_STRING_LIST, 0,       "选项1|选项2|选项3"),
    P("style.combo-placeholder", "提示文本",   "未选中时显示的提示文字",               ALG_PROP_TEXT,        kStyle),
    P("class",                   "样式类",     "匹配 CSS 规则的类名",                 ALG_PROP_TEXT,        kDesign),
    P("visible",                 "可视",       "组件是否可见",                        ALG_PROP_BOOL,        0,       "1"),
    P("enabled",                 "可用",       "组件是否可用",                        ALG_PROP_BOOL,        0,       "1"),
    P("style.background-color",  "背景颜色",   "底色",                               ALG_PROP_COLOR,       kSGroup),
    P("style.border-color",      "边框颜色",   "边框颜色",                           ALG_PROP_COLOR,       kStyle),
    P("style.border-radius",     "圆角半径",   "圆角半径（像素）",                    ALG_PROP_INT,         kStyle),
    P("style.flex-grow",         "弹性占比",   "在父级行/列容器中的弹性权重",           ALG_PROP_DOUBLE,      kSGroup),
    P("style.margin",            "外边距",     "外边距（像素）",                      ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kNumberProps[] = {
    P("name",                   "名称",     "用于代码引用的唯一组件名",       ALG_PROP_TEXT,   kDesign),
    P("value",                  "当前值",   "当前整数值",                    ALG_PROP_INT,    0,       "10"),
    P("min",                    "最小值",   "允许的最小整数",                ALG_PROP_INT,    0,       "0"),
    P("max",                    "最大值",   "允许的最大整数",                ALG_PROP_INT,    0,       "100"),
    P("step",                   "步进值",   "点击微调箭头的增减步长",         ALG_PROP_INT,    0,       "1"),
    P("class",                  "样式类",   "匹配 CSS 规则的类名",           ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "组件是否可见",                  ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",     "组件是否可用",                  ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色", "底色",                          ALG_PROP_COLOR,  kSGroup),
    P("style.border-color",     "边框颜色", "边框颜色",                      ALG_PROP_COLOR,  kStyle),
    P("style.border-radius",    "圆角半径", "圆角半径（像素）",               ALG_PROP_INT,    kStyle),
    P("style.flex-grow",        "弹性占比", "在父级行/列容器中的弹性权重",     ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",           "外边距",   "外边距（像素）",                 ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kGroupProps[] = {
    P("name",                   "名称",     "用于代码引用的唯一组件名",       ALG_PROP_TEXT,   kDesign),
    P("text",                   "标题",     "分组框左上角标题文字",           ALG_PROP_TEXT,   0,       "$NAME"),
    P("class",                  "样式类",   "匹配 CSS 规则的类名",           ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "组件是否可见",                  ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",     "组件是否可用",                  ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色", "底色",                          ALG_PROP_COLOR,  kSGroup),
    P("style.color",            "文字颜色", "标题文字颜色",                  ALG_PROP_COLOR,  kStyle),
    P("style.border-color",     "边框颜色", "边框颜色",                      ALG_PROP_COLOR,  kStyle),
    P("style.border-radius",    "圆角半径", "圆角半径（像素）",               ALG_PROP_INT,    kStyle),
    P("style.flex-grow",        "弹性占比", "在父级行/列容器中的弹性权重",     ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",           "外边距",   "外边距（像素）",                 ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kHyperlinkProps[] = {
    P("name",                      "名称",       "用于代码引用的唯一组件名",                         ALG_PROP_TEXT,   kDesign),
    P("text",                      "标题",       "支持 <a href=\"URL\">文本</a> 标记的超链接文字",    ALG_PROP_TEXT,   0,       "<a href=\"https://example.com\">$NAME</a>"),
    P("class",                     "样式类",     "匹配 CSS 规则的类名",                             ALG_PROP_TEXT,   kDesign),
    P("visible",                   "可视",       "组件是否可见",                                    ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                   "可用",       "组件是否可点击",                                  ALG_PROP_BOOL,   0,       "1"),
    P("style.hyperlink-color",     "链接颜色",   "链接常态文字颜色",                                ALG_PROP_COLOR,  kSGroup),
    P("style.hyperlink-underline", "显示下划线", "是否显示下划线",                                  ALG_PROP_BOOL,   kStyle,  "1"),
    P("style.font-size",           "字号",       "字体大小（像素）",                                 ALG_PROP_INT,    kStyle),
    P("style.flex-grow",           "弹性占比",   "在父级行/列容器中的弹性权重",                       ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",              "外边距",     "外边距（像素）",                                   ALG_PROP_TEXT,   kStyle),
};

// --- 13..34 新增高频全平台标准组件属性表 ---

constexpr alg_prop_meta kImageViewProps[] = {
    P("name",               "名称",     "唯一组件名",                         ALG_PROP_TEXT,   kDesign),
    P("src",                "图片路径", "本地图像路径或 SVG 文件路径",         ALG_PROP_TEXT),
    P("style.image-fit",    "缩放模式", "图片缩放与裁切方式",                  ALG_PROP_CHOICE, kStyle,  "1", kChoicesImageFit),
    P("class",              "样式类",   "CSS 类名",                          ALG_PROP_TEXT,   kDesign),
    P("visible",            "可视",     "是否可见",                          ALG_PROP_BOOL,   0,       "1"),
    P("style.image-bg",     "背景颜色", "留白区域背景色",                     ALG_PROP_COLOR,  kSGroup, "#F1F5F9"),
    P("style.image-border", "边框颜色", "图片框描边颜色",                     ALG_PROP_COLOR,  kStyle,  "#CBD5E1"),
    P("style.flex-grow",    "弹性占比", "父级弹性容器权重",                   ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",       "外边距",   "外边距（像素）",                     ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kIconBtnProps[] = {
    P("name",                   "名称",     "唯一组件名",                ALG_PROP_TEXT,   kDesign),
    P("text",                   "标题",     "按钮文字",                  ALG_PROP_TEXT,   0,       "$NAME"),
    P("src",                    "图标路径", "图标图片或 SVG 路径",        ALG_PROP_TEXT),
    P("icon-align",             "图标位置", "图标相对文字的排布方向",     ALG_PROP_CHOICE, 0,       "0", kChoicesIconAlign),
    P("icon-size",              "图标尺寸", "图标边长（像素）",           ALG_PROP_INT,    0,       "16"),
    P("class",                  "样式类",   "CSS 类名",                 ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "是否可见",                 ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",     "是否可点击",               ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色", "按钮底色",                  ALG_PROP_COLOR,  kSGroup),
    P("style.color",            "文字颜色", "文字颜色",                  ALG_PROP_COLOR,  kStyle),
    P("style.border-radius",    "圆角半径", "圆角半径（像素）",           ALG_PROP_INT,    kStyle,  "6"),
    P("style.margin",           "外边距",   "外边距（像素）",             ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kSplitBtnProps[] = {
    P("name",            "名称",     "唯一组件名",          ALG_PROP_TEXT,  kDesign),
    P("text",            "标题",     "主按钮文字",          ALG_PROP_TEXT,  0,      "$NAME"),
    P("indicator-color", "指示条色", "底部彩色状态条颜色",   ALG_PROP_COLOR, 0,      "#3B82F6"),
    P("class",           "样式类",   "CSS 类名",           ALG_PROP_TEXT,  kDesign),
    P("visible",         "可视",     "是否可见",           ALG_PROP_BOOL,  0,      "1"),
    P("enabled",         "可用",     "是否可用",           ALG_PROP_BOOL,  0,      "1"),
    P("style.margin",    "外边距",   "外边距（像素）",      ALG_PROP_TEXT,  kStyle),
};

constexpr alg_prop_meta kPageHostProps[] = {
    P("name",          "名称",         "唯一组件名",                       ALG_PROP_TEXT,   kDesign),
    P("class",         "样式类",       "CSS 类名",                        ALG_PROP_TEXT,   kDesign),
    P("visible",       "可视",         "是否可见",                         ALG_PROP_BOOL,   0, "1"),
    P("enabled",       "可用",         "是否可用",                         ALG_PROP_BOOL,   0, "1"),
    P("initialPage",   "初始页面",     "首次加载的页面名称",               ALG_PROP_TEXT,   kDesign),
    P("transition",    "页面切换动效", "进入和返回时的过渡方式",           ALG_PROP_CHOICE, kDesign, "slide", "无=none|滑动=slide|淡入=fade"),
    P("duration",      "动效时长",     "动画时长（毫秒，0 到 5000）",      ALG_PROP_INT,    kDesign, "250"),
    P("autoBack",      "自动处理返回键", "按返回键时回到上一页",           ALG_PROP_BOOL,   kDesign, "1"),
    P("cachePages",    "页面缓存",     "保存历史页面的控件与状态",         ALG_PROP_BOOL,   kDesign, "1"),
    P("swipeBack",     "侧滑返回",     "从页面左边缘向右滑动返回",         ALG_PROP_BOOL,   kDesign, "0"),
};

constexpr alg_prop_meta kScrollViewProps[] = {
    P("name",                   "名称",     "唯一组件名",                ALG_PROP_TEXT,   kDesign),
    P("class",                  "样式类",   "CSS 类名",                 ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "是否可见",                 ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",     "是否可用",                 ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色", "滚动区底色",                ALG_PROP_COLOR,  kSGroup, "#FFFFFF"),
    P("style.border-color",     "边框颜色", "边框颜色",                  ALG_PROP_COLOR,  kStyle,  "#CBD5E1"),
    P("style.border-width",     "边框宽度", "边框宽度（像素）",           ALG_PROP_INT,    kStyle,  "1"),
    P("style.border-radius",    "圆角半径", "圆角半径（像素）",           ALG_PROP_INT,    kStyle,  "6"),
    P("style.flex-grow",        "弹性占比", "父级弹性容器权重",           ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",           "外边距",   "外边距（像素）",             ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kTabProps[] = {
    P("name",                "名称",     "唯一组件名",                        ALG_PROP_TEXT,        kDesign),
    P("page-titles",         "标签页",   "各页标题列表（以 | 分隔）",          ALG_PROP_STRING_LIST, 0,       "标签页1|标签页2|标签页3"),
    P("selected",            "现行子夹", "当前选中页索引（0 基）",             ALG_PROP_INT,         0,       "0"),
    P("style.tab-placement", "标签位置", "标签条停靠方向",                    ALG_PROP_CHOICE,      kStyle,  "0", kChoicesTabPlace),
    P("style.tab-variant",   "视觉风格", "选项卡外观样式",                    ALG_PROP_CHOICE,      kStyle,  "1", kChoicesTabVar),
    P("class",               "样式类",   "CSS 类名",                         ALG_PROP_TEXT,        kDesign),
    P("visible",             "可视",     "是否可见",                         ALG_PROP_BOOL,        0,       "1"),
    P("style.tab-track",     "标签条色", "标签栏底色",                        ALG_PROP_COLOR,       kSGroup),
    P("style.tab-pill",      "选中底色", "选中标签页高亮底色",                ALG_PROP_COLOR,       kStyle),
    P("style.flex-grow",     "弹性占比", "父级弹性容器权重",                  ALG_PROP_DOUBLE,      kSGroup),
    P("style.margin",        "外边距",   "外边距（像素）",                    ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kSegmentedProps[] = {
    P("name",                      "名称",     "唯一组件名",                    ALG_PROP_TEXT,        kDesign),
    P("items",                     "分段项",   "各分段名称（以 | 分隔）",        ALG_PROP_STRING_LIST, 0,       "全部|进行中|已完成"),
    P("selected",                  "现行选中", "当前选中的分段索引（0 基）",     ALG_PROP_INT,         0,       "0"),
    P("class",                     "样式类",   "CSS 类名",                     ALG_PROP_TEXT,        kDesign),
    P("visible",                   "可视",     "是否可见",                     ALG_PROP_BOOL,        0,       "1"),
    P("enabled",                   "可用",     "是否可用",                     ALG_PROP_BOOL,        0,       "1"),
    P("style.background-color",    "轨道底色", "分段轨道背景色",                ALG_PROP_COLOR,       kSGroup),
    P("style.segment-pill",        "滑块颜色", "选中胶囊高亮色",                ALG_PROP_COLOR,       kStyle),
    P("style.segment-text-active", "选中字色", "选中项文字颜色",                ALG_PROP_COLOR,       kStyle),
    P("style.flex-grow",           "弹性占比", "父级弹性容器权重",              ALG_PROP_DOUBLE,      kSGroup),
    P("style.margin",              "外边距",   "外边距（像素）",                ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kSplitterProps[] = {
    P("name",                       "名称",     "唯一组件名",          ALG_PROP_TEXT,   kDesign),
    P("orientation",                "分割方向", "左右并排或上下堆叠",   ALG_PROP_CHOICE, 0,       "0", kChoicesOrient),
    P("class",                      "样式类",   "CSS 类名",           ALG_PROP_TEXT,   kDesign),
    P("visible",                    "可视",     "是否可见",           ALG_PROP_BOOL,   0,       "1"),
    P("style.splitter-handle-size", "手柄厚度", "分隔条厚度（像素）",   ALG_PROP_INT,    kSGroup, "5"),
    P("style.splitter-handle-color","手柄颜色", "分隔条常态颜色",      ALG_PROP_COLOR,  kStyle),
    P("style.flex-grow",            "弹性占比", "父级弹性容器权重",     ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",               "外边距",   "外边距（像素）",       ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kAccordionProps[] = {
    P("name",                          "名称",     "唯一组件名",                    ALG_PROP_TEXT,        kDesign),
    P("items",                         "分组列表", "折叠分组标题（以 | 分隔）",      ALG_PROP_STRING_LIST, 0,       "基础设置|显示主题|高级选项"),
    P("selected",                      "焦点分组", "当前聚焦分组索引",              ALG_PROP_INT,         0,       "0"),
    P("style.accordion-single-expand", "互斥展开", "开启后同时只展开一个分组",       ALG_PROP_BOOL,        kStyle,  "1"),
    P("class",                         "样式类",   "CSS 类名",                     ALG_PROP_TEXT,        kDesign),
    P("visible",                       "可视",     "是否可见",                     ALG_PROP_BOOL,        0,       "1"),
    P("style.accordion-header-background", "分组头底色", "标题栏背景色",            ALG_PROP_COLOR,       kSGroup),
    P("style.flex-grow",               "弹性占比", "父级弹性容器权重",              ALG_PROP_DOUBLE,      kSGroup),
    P("style.margin",                  "外边距",   "外边距（像素）",                ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kRollMenuProps[] = {
    P("name",                    "名称",     "唯一组件名",                                    ALG_PROP_TEXT,        kDesign),
    P("items",                   "菜单结构", "格式：分组1:项A,项B|分组2:项C,项D",             ALG_PROP_STRING_LIST, 0,       "常用导航:概览,任务,消息|系统管理:成员,设置"),
    P("single-expand",           "单组展开", "同时仅保持一个分组展开",                         ALG_PROP_BOOL,        0,       "0"),
    P("layout-mode",             "布局形态", "普通列表或 Outlook 抽屉风格",                   ALG_PROP_CHOICE,      0,       "0", kChoicesRollMode),
    P("class",                   "样式类",   "CSS 类名",                                     ALG_PROP_TEXT,        kDesign),
    P("visible",                 "可视",     "是否可见",                                     ALG_PROP_BOOL,        0,       "1"),
    P("style.roll-accent-color", "强调色",   "选中项左侧指示条颜色",                          ALG_PROP_COLOR,       kSGroup),
    P("style.flex-grow",         "弹性占比", "父级弹性容器权重",                              ALG_PROP_DOUBLE,      kSGroup),
    P("style.margin",            "外边距",   "外边距（像素）",                                ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kCircleProgressProps[] = {
    P("name",                   "名称",     "唯一组件名",           ALG_PROP_TEXT,   kDesign),
    P("value",                  "当前值",   "当前数值（0..满值）",   ALG_PROP_DOUBLE, 0,       "72"),
    P("range",                  "满值",     "进度上限（默认 100）",  ALG_PROP_DOUBLE, 0,       "100"),
    P("class",                  "样式类",   "CSS 类名",            ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "是否可见",            ALG_PROP_BOOL,   0,       "1"),
    P("style.circle-fill",      "进度颜色", "进度圆弧颜色",         ALG_PROP_COLOR,  kSGroup, "#3B82F6"),
    P("style.circle-track",     "轨道颜色", "底圈轨道颜色",         ALG_PROP_COLOR,  kStyle),
    P("style.circle-text",      "文字颜色", "中心百分比文字颜色",    ALG_PROP_COLOR,  kStyle),
    P("style.circle-thickness", "环厚度",   "进度环线宽（像素）",    ALG_PROP_INT,    kStyle,  "8"),
    P("style.margin",           "外边距",   "外边距（像素）",       ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kSpinnerProps[] = {
    P("name",                  "名称",     "唯一组件名",           ALG_PROP_TEXT,   kDesign),
    P("style.spinner-running", "运行动画", "是否持续旋转",         ALG_PROP_BOOL,   kStyle,  "1"),
    P("style.spinner-speed",   "转速",     "每秒旋转圈数",         ALG_PROP_DOUBLE, kStyle,  "1.1"),
    P("style.spinner-dots",    "圆点数",   "圆环光点数量",         ALG_PROP_INT,    kStyle,  "8"),
    P("class",                 "样式类",   "CSS 类名",            ALG_PROP_TEXT,   kDesign),
    P("visible",               "可视",     "是否可见",            ALG_PROP_BOOL,   0,       "1"),
    P("style.spinner-color",   "指示颜色", "旋转点颜色",           ALG_PROP_COLOR,  kSGroup, "#3B82F6"),
    P("style.margin",          "外边距",   "外边距（像素）",       ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kDateBoxProps[] = {
    P("name",                   "名称",         "唯一组件名",                                        ALG_PROP_TEXT,   kDesign),
    P("date",                   "日期",         "当前公历日期（YYYY-MM-DD）",                         ALG_PROP_TEXT,   0,       "2026-12-15"),
    P("format",                 "显示格式",     "日期文本格式化方式",                                 ALG_PROP_CHOICE, 0,       "0", kChoicesDateFmt),
    P("show-lunar",             "显示农历",     "弹出月历中显示农历、节气与节日",                      ALG_PROP_BOOL,   0,       "0"),
    P("format-text",            "格式化文本",   "自定义格式模板（%Y干支 %S属相 %M月 %D日 %y-%m-%d %J节气 %F节日）", ALG_PROP_TEXT, 0, ""),
    P("text",                   "显示文本",     "框内当前显示的格式化日期文本",                        ALG_PROP_TEXT,   kRO),
    P("lunar-year",             "农历年",       "当前农历年份（1900..2100，修改自动换算公历）",        ALG_PROP_INT,    kGroup),
    P("lunar-month",            "农历月",       "当前农历月份（1..12，修改自动换算公历）",             ALG_PROP_INT),
    P("lunar-day",              "农历日",       "当前农历日份（1..30，修改自动换算公历）",             ALG_PROP_INT),
    P("lunar-leap",             "是否闰月",     "当前农历月是否为闰月",                               ALG_PROP_BOOL),
    P("lunar-year-text",        "农历年份",     "干支年份文本（如 丙午）",                            ALG_PROP_TEXT,   kROGroup),
    P("lunar-month-text",       "农历月份",     "中文农历月份文本（如 冬月 / 闰六月）",               ALG_PROP_TEXT,   kRO),
    P("lunar-day-text",         "农历日份",     "中文农历日份文本（如 初七）",                        ALG_PROP_TEXT,   kRO),
    P("zodiac",                 "属相",         "生肖属相（鼠牛虎兔龙蛇马羊猴鸡狗猪）",                ALG_PROP_TEXT,   kRO),
    P("solar-term",             "节气",         "当天二十四节气名称（非节气为空）",                   ALG_PROP_TEXT,   kRO),
    P("festival",               "节日",         "当天传统/常用节日名称（非节日为空）",                 ALG_PROP_TEXT,   kRO),
    P("weekday",                "星期",         "1=周一 .. 7=周日",                                  ALG_PROP_INT,    kRO),
    P("lunar-month-days",       "农历本月天数", "当前农历月份总天数（29 或 30）",                     ALG_PROP_INT,    kRO),
    P("lunar-year-days",        "农历本年天数", "当前农历年份总天数（353..385）",                     ALG_PROP_INT,    kRO),
    P("lunar-text",             "农历文本",     "完整干支生肖农历文本（如 丙午马年 冬月初七）",        ALG_PROP_TEXT,   kRO),
    P("class",                  "样式类",       "CSS 类名",                                          ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",         "是否可见",                                          ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",         "是否可用",                                          ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色",     "底色",                                              ALG_PROP_COLOR,  kSGroup),
    P("style.border-color",     "边框颜色",     "边框颜色",                                          ALG_PROP_COLOR,  kStyle),
    P("style.margin",           "外边距",       "外边距（像素）",                                     ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kCalendarProps[] = {
    P("name",                     "名称",         "唯一组件名",                                        ALG_PROP_TEXT,  kDesign),
    P("date",                     "选中日期",     "当前选中公历日期（YYYY-MM-DD）",                     ALG_PROP_TEXT,  0,      "2026-12-15"),
    P("show-lunar",               "显示农历",     "开启双行显示农历、节气与节日",                       ALG_PROP_BOOL,  0,      "0"),
    P("format-text",              "格式化文本",   "自定义日期文本格式模板（%Y/%S/%M/%D/%y/%m/%d/%J/%F）", ALG_PROP_TEXT, 0, ""),
    P("text",                     "日期文本",     "按格式化文本生成的当前选中日期文本",                  ALG_PROP_TEXT,  kRO),
    P("lunar-year",               "农历年",       "当前农历年份（1900..2100，修改自动换算公历）",        ALG_PROP_INT,   kGroup),
    P("lunar-month",              "农历月",       "当前农历月份（1..12，修改自动换算公历）",             ALG_PROP_INT),
    P("lunar-day",                "农历日",       "当前农历日份（1..30，修改自动换算公历）",             ALG_PROP_INT),
    P("lunar-leap",               "是否闰月",     "当前农历月是否为闰月",                               ALG_PROP_BOOL),
    P("lunar-year-text",          "农历年份",     "干支年份文本（如 丙午）",                            ALG_PROP_TEXT,  kROGroup),
    P("lunar-month-text",         "农历月份",     "中文农历月份文本（如 冬月 / 闰六月）",               ALG_PROP_TEXT,  kRO),
    P("lunar-day-text",           "农历日份",     "中文农历日份文本（如 初七）",                        ALG_PROP_TEXT,  kRO),
    P("zodiac",                   "属相",         "生肖属相（鼠牛虎兔龙蛇马羊猴鸡狗猪）",                ALG_PROP_TEXT,  kRO),
    P("solar-term",               "节气",         "当天二十四节气名称（非节气为空）",                   ALG_PROP_TEXT,  kRO),
    P("festival",                 "节日",         "当天传统/常用节日名称（非节日为空）",                 ALG_PROP_TEXT,  kRO),
    P("weekday",                  "星期",         "1=周一 .. 7=周日",                                  ALG_PROP_INT,   kRO),
    P("lunar-month-days",         "农历本月天数", "当前农历月份总天数（29 或 30）",                     ALG_PROP_INT,   kRO),
    P("lunar-year-days",          "农历本年天数", "当前农历年份总天数（353..385）",                     ALG_PROP_INT,   kRO),
    P("lunar-text",               "农历文本",     "完整干支生肖农历文本（如 丙午马年 冬月初七）",        ALG_PROP_TEXT,  kRO),
    P("class",                    "样式类",       "CSS 类名",                                          ALG_PROP_TEXT,  kDesign),
    P("visible",                  "可视",         "是否可见",                                          ALG_PROP_BOOL,  0,      "1"),
    P("style.cal-selected",       "选中底色",     "选中日期格子填充色",                                 ALG_PROP_COLOR, kSGroup),
    P("style.cal-today",          "今日底色",     "当天日期高亮底色",                                   ALG_PROP_COLOR, kStyle),
    P("style.cal-lunar-color",    "农历文字色",   "普通农历副标签文字色",                               ALG_PROP_COLOR, kStyle),
    P("style.cal-festival-color", "节气节日色",   "二十四节气与传统节日强调色",                         ALG_PROP_COLOR, kStyle),
    P("style.margin",             "外边距",       "外边距（像素）",                                     ALG_PROP_TEXT,  kStyle),
};

constexpr alg_prop_meta kLunarDateBoxProps[] = {
    P("name",                   "名称",         "唯一组件名",                                        ALG_PROP_TEXT,   kDesign),
    P("date",                   "公历日期",     "当前公历日期（YYYY-MM-DD）",                         ALG_PROP_TEXT,   0,       "2026-12-15"),
    P("lunar-year",             "农历年",       "当前农历年份（1900..2100，修改自动换算公历）",        ALG_PROP_INT),
    P("lunar-month",            "农历月",       "当前农历月份（1..12，修改自动换算公历）",             ALG_PROP_INT),
    P("lunar-day",              "农历日",       "当前农历日份（1..30，修改自动换算公历）",             ALG_PROP_INT),
    P("lunar-leap",             "是否闰月",     "当前农历月是否为闰月",                               ALG_PROP_BOOL),
    P("format-text",            "格式化文本",   "自定义格式模板（默认 %Y年(%S)%M%D %y-%m-%d）",       ALG_PROP_TEXT,   kGroup,  "%Y年(%S)%M%D %y-%m-%d"),
    P("text",                   "显示文本",     "框内按格式化文本显示的日期文本",                      ALG_PROP_TEXT,   kRO),
    P("format",                 "显示格式",     "格式化文本清空后的回退预设格式",                      ALG_PROP_CHOICE, 0,       "3", kChoicesDateFmt),
    P("show-lunar",             "显示农历",     "弹出月历中显示农历、节气与节日",                      ALG_PROP_BOOL,   0,       "1"),
    P("lunar-year-text",        "农历年份",     "干支年份文本（如 丙午）",                            ALG_PROP_TEXT,   kROGroup),
    P("lunar-month-text",       "农历月份",     "中文农历月份文本（如 冬月 / 闰六月）",               ALG_PROP_TEXT,   kRO),
    P("lunar-day-text",         "农历日份",     "中文农历日份文本（如 初七）",                        ALG_PROP_TEXT,   kRO),
    P("zodiac",                 "属相",         "生肖属相（鼠牛虎兔龙蛇马羊猴鸡狗猪）",                ALG_PROP_TEXT,   kRO),
    P("solar-term",             "节气",         "当天二十四节气名称（非节气为空）",                   ALG_PROP_TEXT,   kRO),
    P("festival",               "节日",         "当天传统/常用节日名称（非节日为空）",                 ALG_PROP_TEXT,   kRO),
    P("weekday",                "星期",         "1=周一 .. 7=周日",                                  ALG_PROP_INT,    kRO),
    P("lunar-month-days",       "农历本月天数", "当前农历月份总天数（29 或 30）",                     ALG_PROP_INT,    kRO),
    P("lunar-year-days",        "农历本年天数", "当前农历年份总天数（353..385）",                     ALG_PROP_INT,    kRO),
    P("lunar-text",             "农历文本",     "完整干支生肖农历文本（如 丙午马年 冬月初七）",        ALG_PROP_TEXT,   kRO),
    P("class",                  "样式类",       "CSS 类名",                                          ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",         "是否可见",                                          ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",         "是否可用",                                          ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色",     "底色",                                              ALG_PROP_COLOR,  kSGroup),
    P("style.border-color",     "边框颜色",     "边框颜色",                                          ALG_PROP_COLOR,  kStyle),
    P("style.margin",           "外边距",       "外边距（像素）",                                     ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kLunarCalendarProps[] = {
    P("name",                     "名称",         "唯一组件名",                                        ALG_PROP_TEXT,  kDesign),
    P("date",                     "公历日期",     "当前选中公历日期（YYYY-MM-DD）",                     ALG_PROP_TEXT,  0,      "2026-12-15"),
    P("lunar-year",               "农历年",       "当前农历年份（1900..2100，修改自动换算公历）",        ALG_PROP_INT),
    P("lunar-month",              "农历月",       "当前农历月份（1..12，修改自动换算公历）",             ALG_PROP_INT),
    P("lunar-day",                "农历日",       "当前农历日份（1..30，修改自动换算公历）",             ALG_PROP_INT),
    P("lunar-leap",               "是否闰月",     "当前农历月是否为闰月",                               ALG_PROP_BOOL),
    P("format-text",              "格式化文本",   "自定义日期文本格式模板（%Y/%S/%M/%D/%y/%m/%d/%J/%F）", ALG_PROP_TEXT, kGroup, "%Y年(%S)%M%D %y-%m-%d"),
    P("text",                     "日期文本",     "按格式化文本生成的当前选中日期文本",                  ALG_PROP_TEXT,  kRO),
    P("show-lunar",               "显示农历",     "双行显示农历、节气与节日（默认开启）",                ALG_PROP_BOOL,  0,      "1"),
    P("lunar-year-text",          "农历年份",     "干支年份文本（如 丙午）",                            ALG_PROP_TEXT,  kROGroup),
    P("lunar-month-text",         "农历月份",     "中文农历月份文本（如 冬月 / 闰六月）",               ALG_PROP_TEXT,  kRO),
    P("lunar-day-text",           "农历日份",     "中文农历日份文本（如 初七）",                        ALG_PROP_TEXT,  kRO),
    P("zodiac",                   "属相",         "生肖属相（鼠牛虎兔龙蛇马羊猴鸡狗猪）",                ALG_PROP_TEXT,  kRO),
    P("solar-term",               "节气",         "当天二十四节气名称（非节气为空）",                   ALG_PROP_TEXT,  kRO),
    P("festival",                 "节日",         "当天传统/常用节日名称（非节日为空）",                 ALG_PROP_TEXT,  kRO),
    P("weekday",                  "星期",         "1=周一 .. 7=周日",                                  ALG_PROP_INT,   kRO),
    P("lunar-month-days",         "农历本月天数", "当前农历月份总天数（29 或 30）",                     ALG_PROP_INT,   kRO),
    P("lunar-year-days",          "农历本年天数", "当前农历年份总天数（353..385）",                     ALG_PROP_INT,   kRO),
    P("lunar-text",               "农历文本",     "完整干支生肖农历文本（如 丙午马年 冬月初七）",        ALG_PROP_TEXT,  kRO),
    P("class",                    "样式类",       "CSS 类名",                                          ALG_PROP_TEXT,  kDesign),
    P("visible",                  "可视",         "是否可见",                                          ALG_PROP_BOOL,  0,      "1"),
    P("style.cal-selected",       "选中底色",     "选中日期格子填充色",                                 ALG_PROP_COLOR, kSGroup),
    P("style.cal-today",          "今日底色",     "当天日期高亮底色",                                   ALG_PROP_COLOR, kStyle),
    P("style.cal-lunar-color",    "农历文字色",   "普通农历副标签文字色",                               ALG_PROP_COLOR, kStyle),
    P("style.cal-festival-color", "节气节日色",   "二十四节气与传统节日强调色",                         ALG_PROP_COLOR, kStyle),
    P("style.margin",             "外边距",       "外边距（像素）",                                     ALG_PROP_TEXT,  kStyle),
};

constexpr alg_prop_meta kHotkeyProps[] = {
    P("name",                        "名称",         "唯一组件名",           ALG_PROP_TEXT,  kDesign),
    P("style.hotkey-allow-mod-only", "允许纯修饰键", "是否允许仅含 Ctrl/Shift/Alt", ALG_PROP_BOOL, kStyle, "1"),
    P("style.hotkey-placeholder",    "显示占位提示", "未录入热键时显示提示",  ALG_PROP_BOOL,  kStyle, "1"),
    P("class",                       "样式类",       "CSS 类名",            ALG_PROP_TEXT,  kDesign),
    P("visible",                     "可视",         "是否可见",            ALG_PROP_BOOL,  0,      "1"),
    P("enabled",                     "可用",         "是否可用",            ALG_PROP_BOOL,  0,      "1"),
    P("style.hotkey-bg",             "背景颜色",     "热键框底色",           ALG_PROP_COLOR, kSGroup),
    P("style.hotkey-border",         "边框颜色",     "热键框边框色",         ALG_PROP_COLOR, kStyle),
    P("style.margin",                "外边距",       "外边距（像素）",       ALG_PROP_TEXT,  kStyle),
};

constexpr alg_prop_meta kIpAddressProps[] = {
    P("name",                   "名称",     "唯一组件名",           ALG_PROP_TEXT,  kDesign),
    P("ip",                     "IP地址",   "IPv4 地址文本",        ALG_PROP_TEXT,  0,      "127.0.0.1"),
    P("class",                  "样式类",   "CSS 类名",            ALG_PROP_TEXT,  kDesign),
    P("visible",                "可视",     "是否可见",            ALG_PROP_BOOL,  0,      "1"),
    P("enabled",                "可用",     "是否可用",            ALG_PROP_BOOL,  0,      "1"),
    P("style.background-color", "背景颜色", "底色",                ALG_PROP_COLOR, kSGroup),
    P("style.border-color",     "边框颜色", "边框颜色",            ALG_PROP_COLOR, kStyle),
    P("style.ipaddr-dot",       "分隔点色", "四段之间小数点颜色",   ALG_PROP_COLOR, kStyle),
    P("style.margin",           "外边距",   "外边距（像素）",       ALG_PROP_TEXT,  kStyle),
};

constexpr alg_prop_meta kColorPickerProps[] = {
    P("name",                     "名称",       "唯一组件名",         ALG_PROP_TEXT,  kDesign),
    P("color",                    "当前颜色",   "选中的颜色值",       ALG_PROP_COLOR, 0,      "#3B82F6"),
    P("allow-none",               "允许无颜色", "是否允许清空为透明",  ALG_PROP_BOOL,  0,      "0"),
    P("class",                    "样式类",     "CSS 类名",          ALG_PROP_TEXT,  kDesign),
    P("visible",                  "可视",       "是否可见",          ALG_PROP_BOOL,  0,      "1"),
    P("enabled",                  "可用",       "是否可用",          ALG_PROP_BOOL,  0,      "1"),
    P("style.colorpicker-border", "边框颜色",   "取色框描边色",       ALG_PROP_COLOR, kSGroup),
    P("style.margin",             "外边距",     "外边距（像素）",     ALG_PROP_TEXT,  kStyle),
};

constexpr alg_prop_meta kListViewProps[] = {
    P("name",                      "名称",         "唯一组件名",                                    ALG_PROP_TEXT,        kDesign),
    P("view-mode",                 "视图模式",     "报表 / 单列列表 / 图标 / 平铺",                 ALG_PROP_CHOICE,      0,       "0", kChoicesListMode),
    P("columns",                   "表头列",       "列标题列表（以 | 分隔）",                       ALG_PROP_STRING_LIST, 0,       "名称|状态|数值"),
    P("items",                     "行数据",       "行间以 | 分隔，单元格以 , 分隔",                ALG_PROP_STRING_LIST, 0,       "服务A,运行中,98|服务B,待机,64|服务C,正常,85"),
    P("selected",                  "现行选中",     "当前选中行索引（-1=未选）",                     ALG_PROP_INT,         0,       "0"),
    P("show-checkbox",             "显示复选框",   "首列显示复选框（等价选择列表框）",               ALG_PROP_BOOL,        0,       "0"),
    P("checked-rows",              "勾选行",       "已勾选行号列表（逗号分隔，如 0,2）",             ALG_PROP_TEXT,        0,       ""),
    P("cell-mode",                 "单元格模式",   "开启电子表格单元格选择、矩形多选与双击原地编辑", ALG_PROP_BOOL,        kGroup,  "0"),
    P("frozen-cols",               "冻结列数",     "左侧冻结不随横向滚动移动的列数",                ALG_PROP_INT,         0,       "0"),
    P("fill-handle",               "自动填充柄",   "选区右下角 7x7 拖拉序列填充柄（需单元格模式）", ALG_PROP_BOOL,        0,       "0"),
    P("tab-enter-edit",            "Tab连续录入",  "单元格编辑态按 Tab 自动提交并跳入下一格",       ALG_PROP_BOOL,        0,       "0"),
    P("undo-enabled",              "表格撤销",     "启用 Ctrl+Z / Ctrl+Y 单元格编辑撤销栈",        ALG_PROP_BOOL,        0,       "0"),
    P("class",                     "样式类",       "CSS 类名",                                     ALG_PROP_TEXT,        kDesign),
    P("visible",                   "可视",         "是否可见",                                     ALG_PROP_BOOL,        0,       "1"),
    P("style.list-row-height",     "行高",         "每行像素高度",                                  ALG_PROP_INT,         kSGroup, "30"),
    P("style.list-line-color",     "横向网格线",   "行分隔线颜色",                                  ALG_PROP_COLOR,       kStyle),
    P("style.list-col-line-color", "竖向网格线",   "列分隔线颜色（设为浅灰呈完整电子表格网格）",     ALG_PROP_COLOR,       kStyle),
    P("style.list-stripe",         "斑马纹色",     "奇数行交替底色",                                ALG_PROP_COLOR,       kStyle),
    P("style.list-select-color",   "选中底色",     "选中行高亮色",                                  ALG_PROP_COLOR,       kStyle),
    P("style.flex-grow",           "弹性占比",     "父级弹性容器权重",                              ALG_PROP_DOUBLE,      kSGroup),
    P("style.margin",              "外边距",       "外边距（像素）",                                ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kTreeProps[] = {
    P("name",                   "名称",     "唯一组件名",           ALG_PROP_TEXT,   kDesign),
    P("selected",               "现行选中", "当前选中节点 ID",      ALG_PROP_INT,    0,       "-1"),
    P("class",                  "样式类",   "CSS 类名",            ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "是否可见",            ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色", "树视图底色",           ALG_PROP_COLOR,  kSGroup),
    P("style.border-color",     "边框颜色", "边框颜色",             ALG_PROP_COLOR,  kStyle),
    P("style.flex-grow",        "弹性占比", "父级弹性容器权重",     ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",           "外边距",   "外边距（像素）",       ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kRichTextProps[] = {
    P("name",                   "名称",     "唯一组件名",           ALG_PROP_TEXT,   kDesign),
    P("text",                   "内容",     "富文本纯文本内容",     ALG_PROP_TEXT,   0,       "富文本内容示例"),
    P("readonly",               "只读",     "禁止修改内容",         ALG_PROP_BOOL,   0,       "0"),
    P("class",                  "样式类",   "CSS 类名",            ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "是否可见",            ALG_PROP_BOOL,   0,       "1"),
    P("enabled",                "可用",     "是否可用",            ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色", "编辑区底色",           ALG_PROP_COLOR,  kSGroup, "#FFFFFF"),
    P("style.color",            "文字颜色", "默认文字颜色",         ALG_PROP_COLOR,  kStyle),
    P("style.border-color",     "边框颜色", "边框颜色",             ALG_PROP_COLOR,  kStyle,  "#CBD5E1"),
    P("style.flex-grow",        "弹性占比", "父级弹性容器权重",     ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",           "外边距",   "外边距（像素）",       ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kLineChartProps[] = {
    P("name",             "名称",     "唯一组件名",                    ALG_PROP_TEXT,   kDesign),
    P("values",           "数据点",   "逗号分隔的数值序列",            ALG_PROP_TEXT,   0,       "28,46,35,68,54,82,76"),
    P("min",              "最小值",   "纵轴下界",                     ALG_PROP_DOUBLE, 0,       "0"),
    P("max",              "最大值",   "纵轴上界",                     ALG_PROP_DOUBLE, 0,       "100"),
    P("show-points",      "显示圆点", "是否在折线顶点画数据点",        ALG_PROP_BOOL,   0,       "1"),
    P("class",            "样式类",   "CSS 类名",                     ALG_PROP_TEXT,   kDesign),
    P("visible",          "可视",     "是否可见",                     ALG_PROP_BOOL,   0,       "1"),
    P("style.line-color", "折线颜色", "主折线颜色",                   ALG_PROP_COLOR,  kSGroup, "#3B82F6"),
    P("style.line-fill",  "填充颜色", "折线下方渐变填充色",            ALG_PROP_COLOR,  kStyle,  "#333B82F6"),
    P("style.line-grid",  "网格颜色", "横向参考网格线颜色",            ALG_PROP_COLOR,  kStyle,  "#E2E8F0"),
    P("style.line-width", "线宽",     "折线像素宽度",                 ALG_PROP_INT,    kStyle,  "2"),
    P("style.flex-grow",  "弹性占比", "父级弹性容器权重",             ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",     "外边距",   "外边距（像素）",               ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kBarChartProps[] = {
    P("name",            "名称",     "唯一组件名",                    ALG_PROP_TEXT,        kDesign),
    P("categories",      "分类标签", "X 轴分类名称（以 | 分隔）",      ALG_PROP_STRING_LIST, 0,       "一月|二月|三月|四月"),
    P("values",          "柱状数值", "逗号分隔的柱高数值",            ALG_PROP_TEXT,        0,       "42,68,55,86"),
    P("stacked",         "堆叠模式", "多系列是否堆叠显示",            ALG_PROP_BOOL,        0,       "0"),
    P("depth-3d",        "立体深度", "3D 透视挤压深度（像素，0=平面）", ALG_PROP_DOUBLE,     0,       "0"),
    P("show-values",     "显示数值", "柱顶显示数值标签",              ALG_PROP_BOOL,        0,       "1"),
    P("show-legend",     "显示图例", "顶部显示图例",                  ALG_PROP_BOOL,        0,       "0"),
    P("class",           "样式类",   "CSS 类名",                     ALG_PROP_TEXT,        kDesign),
    P("visible",         "可视",     "是否可见",                     ALG_PROP_BOOL,        0,       "1"),
    P("style.bar-color", "柱体颜色", "主柱体填充颜色",                ALG_PROP_COLOR,       kSGroup, "#3B82F6"),
    P("style.flex-grow", "弹性占比", "父级弹性容器权重",              ALG_PROP_DOUBLE,      kSGroup),
    P("style.margin",    "外边距",   "外边距（像素）",                ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kPieChartProps[] = {
    P("name",        "名称",     "唯一组件名",                         ALG_PROP_TEXT,        kDesign),
    P("slices",      "扇区数据", "格式：名称1:值1|名称2:值2",           ALG_PROP_STRING_LIST, 0,       "桌面端:45|移动端:35|嵌入式:20"),
    P("donut-ratio", "环形内径", "0=实心饼图，0.5=环形图",             ALG_PROP_DOUBLE,      0,       "0.45"),
    P("depth-3d",    "立体深度", "3D 厚度像素（0=平面）",               ALG_PROP_DOUBLE,      0,       "0"),
    P("label-mode",  "标签模式", "扇区标签显示方式",                    ALG_PROP_CHOICE,      0,       "2", kChoicesPieLabel),
    P("show-legend", "显示图例", "是否显示颜色图例",                    ALG_PROP_BOOL,        0,       "1"),
    P("class",       "样式类",   "CSS 类名",                          ALG_PROP_TEXT,        kDesign),
    P("visible",     "可视",     "是否可见",                          ALG_PROP_BOOL,        0,       "1"),
    P("style.margin","外边距",   "外边距（像素）",                     ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kArtTextProps[] = {
    P("name",            "名称",     "唯一组件名",                       ALG_PROP_TEXT,   kDesign),
    P("text",            "标题",     "艺术字文本",                      ALG_PROP_TEXT,   0,       "AlGUI"),
    P("arc-span",        "弧形张角", "0=水平直排，>0 上凸拱形，<0 下凹",  ALG_PROP_DOUBLE, 0,       "0"),
    P("class",           "样式类",   "CSS 类名",                        ALG_PROP_TEXT,   kDesign),
    P("visible",         "可视",     "是否可见",                        ALG_PROP_BOOL,   0,       "1"),
    P("style.color",     "文字颜色", "艺术字主色",                      ALG_PROP_COLOR,  kSGroup, "#2563EB"),
    P("style.font-size", "字号",     "字号（像素）",                    ALG_PROP_INT,    kStyle,  "26"),
    P("style.margin",    "外边距",   "外边距（像素）",                  ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kSealStampProps[] = {
    P("name",        "名称",     "唯一组件名",           ALG_PROP_TEXT,   kDesign),
    P("shape",       "印章形状", "圆形 / 椭圆 / 矩形",   ALG_PROP_CHOICE, 0,       "0", kChoicesSealShape),
    P("top-text",    "上环文字", "顶部弧形排布文字",      ALG_PROP_TEXT,   0,       "矢量电子印章示例"),
    P("center-text", "中心文字", "印章中部文字",          ALG_PROP_TEXT,   0,       "审核通过"),
    P("bottom-text", "底部文字", "印章底部编码或日期",    ALG_PROP_TEXT,   0,       "2026"),
    P("show-star",   "显示五角星","中心是否绘制五角星",    ALG_PROP_BOOL,   0,       "1"),
    P("color",       "印泥颜色", "印章整体颜色",          ALG_PROP_COLOR,  kGroup,  "#D62A2A"),
    P("class",       "样式类",   "CSS 类名",            ALG_PROP_TEXT,   kDesign),
    P("visible",     "可视",     "是否可见",            ALG_PROP_BOOL,   0,       "1"),
    P("style.margin","外边距",   "外边距（像素）",       ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kSlashTableProps[] = {
    P("name",            "名称",     "唯一组件名",                                        ALG_PROP_TEXT,        kDesign),
    P("diag-mode",       "斜线模式", "中文报表左上角斜线分区样式",                          ALG_PROP_CHOICE,      0,       "0", kChoicesDiagMode),
    P("diag-labels",     "斜线标题", "斜线表头各区标题（以 | 分隔）",                       ALG_PROP_STRING_LIST, 0,       "部门|季度"),
    P("items",           "报表数据", "行间以 | 分隔，单元格以 , 分隔（首行表头）",           ALG_PROP_STRING_LIST, 0,       ",Q1,Q2,Q3|研发,128,156,184|产品,92,108,125|运营,76,88,104"),
    P("outer-border",    "外框线型", "报表外框复合边框线型（支持双线/三线拐角斜接）",        ALG_PROP_CHOICE,      kGroup,  "6", kChoicesLineStyle),
    P("grid-border",     "网格线型", "内部网格线型",                                      ALG_PROP_CHOICE,      0,       "1", kChoicesLineStyle),
    P("border-color",    "边框颜色", "外框与表头线颜色",                                  ALG_PROP_COLOR,       0,       "#2A446C"),
    P("class",           "样式类",   "CSS 类名",                                         ALG_PROP_TEXT,        kDesign),
    P("visible",         "可视",     "是否可见",                                         ALG_PROP_BOOL,        0,       "1"),
    P("style.flex-grow", "弹性占比", "父级弹性容器权重",                                  ALG_PROP_DOUBLE,      kSGroup),
    P("style.margin",    "外边距",   "外边距（像素）",                                    ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kVectorCanvasProps[] = {
    P("name",            "名称",     "唯一组件名",                                                   ALG_PROP_TEXT,        kDesign),
    P("show-grid",       "显示网格", "是否绘制辅助对齐网格",                                          ALG_PROP_BOOL,        0,       "1"),
    P("grid-step",       "网格步长", "背景网格间距（像素）",                                          ALG_PROP_DOUBLE,      0,       "20"),
    P("snap",            "吸附对齐", "拖动/缩放图元时自动吸附网格与参考线",                            ALG_PROP_BOOL,        0,       "1"),
    P("shapes",          "预设图形", "格式：类型:x,y,w,h,文字,#填充,#描边（以 | 分隔）",               ALG_PROP_STRING_LIST, 0,       "round_rect:18,24,84,42,开始,#DBEAFE,#2563EB|arrow:102,45,38,2,,#64748B,#64748B|diamond:140,18,92,54,判断,#FEF3C7,#D97706"),
    P("class",           "样式类",   "CSS 类名",                                                    ALG_PROP_TEXT,        kDesign),
    P("visible",         "可视",     "是否可见",                                                    ALG_PROP_BOOL,        0,       "1"),
    P("style.flex-grow", "弹性占比", "父级弹性容器权重",                                             ALG_PROP_DOUBLE,      kSGroup),
    P("style.margin",    "外边距",   "外边距（像素）",                                               ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kSheetTabsProps[] = {
    P("name",            "名称",       "唯一组件名",                                        ALG_PROP_TEXT,        kDesign),
    P("tabs",            "工作表列表", "格式：表名:#强调色（颜色可选，以 | 分隔）",           ALG_PROP_STRING_LIST, 0,       "汇总表:#2563EB|明细表:#10B981|图表页:#F59E0B"),
    P("active",          "当前工作表", "当前激活页索引（0 基）",                             ALG_PROP_INT,         0,       "0"),
    P("split-ratio",     "分割比例",   "标签区与右侧滚动条的宽度占比（0.2..0.9）",            ALG_PROP_DOUBLE,      0,       "0.65"),
    P("class",           "样式类",     "CSS 类名",                                          ALG_PROP_TEXT,        kDesign),
    P("visible",         "可视",       "是否可见",                                          ALG_PROP_BOOL,        0,       "1"),
    P("style.flex-grow", "弹性占比",   "父级弹性容器权重",                                   ALG_PROP_DOUBLE,      kSGroup),
    P("style.margin",    "外边距",     "外边距（像素）",                                     ALG_PROP_TEXT,        kStyle),
};

constexpr alg_prop_meta kRulerProps[] = {
    P("name",            "名称",     "唯一组件名",                    ALG_PROP_TEXT,   kDesign),
    P("orientation",     "标尺方向", "水平或竖直排布",                 ALG_PROP_CHOICE, 0,       "0", kChoicesOrient),
    P("unit",            "刻度单位", "像素 / 毫米 / 厘米 / 英寸 / 磅", ALG_PROP_CHOICE, 0,       "0", kChoicesRulerUnit),
    P("scale",           "缩放倍率", "视图缩放比例（默认 1.0）",       ALG_PROP_DOUBLE, 0,       "1"),
    P("origin",          "原点偏移", "0 刻度起始像素偏移",             ALG_PROP_DOUBLE, 0,       "0"),
    P("cursor-pos",      "游标位置", "实时游标参考线像素位置（<0隐藏）", ALG_PROP_DOUBLE, 0,     "120"),
    P("class",           "样式类",   "CSS 类名",                     ALG_PROP_TEXT,   kDesign),
    P("visible",         "可视",     "是否可见",                     ALG_PROP_BOOL,   0,       "1"),
    P("style.flex-grow", "弹性占比", "父级弹性容器权重",              ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",    "外边距",   "外边距（像素）",                ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kScrollbarProps[] = {
    P("name",                        "名称",     "唯一组件名",              ALG_PROP_TEXT,   kDesign),
    P("vertical",                    "竖向排列", "真=竖向滚动条，假=横向",   ALG_PROP_BOOL,   0,       "1"),
    P("maximum",                     "最大值",   "可滚动总范围",            ALG_PROP_DOUBLE, 0,       "100"),
    P("page",                        "页大小",   "滑块代表的可视长度",      ALG_PROP_DOUBLE, 0,       "25"),
    P("value",                       "当前位置", "当前滚动值",              ALG_PROP_DOUBLE, 0,       "20"),
    P("class",                       "样式类",   "CSS 类名",               ALG_PROP_TEXT,   kDesign),
    P("visible",                     "可视",     "是否可见",               ALG_PROP_BOOL,   0,       "1"),
    P("style.scrollbar-thumb-color", "滑块颜色", "滑块前景填充色",          ALG_PROP_COLOR,  kSGroup),
    P("style.scrollbar-track-color", "轨道颜色", "滚动槽背景色",            ALG_PROP_COLOR,  kStyle),
    P("style.scrollbar-radius",      "圆角半径", "滑块圆角（像素）",        ALG_PROP_INT,    kStyle,  "4"),
    P("style.margin",                "外边距",   "外边距（像素）",          ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kMatrixPickerProps[] = {
    P("name",        "名称",     "唯一组件名",          ALG_PROP_TEXT, kDesign),
    P("rows",        "初始行数", "网格初始显示行数",     ALG_PROP_INT,  0, "5"),
    P("cols",        "初始列数", "网格初始显示列数",     ALG_PROP_INT,  0, "6"),
    P("max-rows",    "最大行数", "可自动扩展的最大行数", ALG_PROP_INT,  0, "10"),
    P("max-cols",    "最大列数", "可自动扩展的最大列数", ALG_PROP_INT,  0, "10"),
    P("class",       "样式类",   "CSS 类名",           ALG_PROP_TEXT, kDesign),
    P("visible",     "可视",     "是否可见",           ALG_PROP_BOOL, 0, "1"),
    P("style.margin","外边距",   "外边距（像素）",      ALG_PROP_TEXT, kStyle),
};

constexpr alg_prop_meta kPaintBoxProps[] = {
    P("name",                   "名称",     "唯一组件名",                  ALG_PROP_TEXT,   kDesign),
    P("text",                   "占位标题", "设计期或未绑定绘制时显示的提示", ALG_PROP_TEXT,   0,       "自绘画布"),
    P("class",                  "样式类",   "CSS 类名",                   ALG_PROP_TEXT,   kDesign),
    P("visible",                "可视",     "是否可见",                   ALG_PROP_BOOL,   0,       "1"),
    P("style.background-color", "背景颜色", "画布底层填充色",              ALG_PROP_COLOR,  kSGroup, "#0F172A"),
    P("style.border-color",     "边框颜色", "画布外边框颜色",              ALG_PROP_COLOR,  kStyle,  "#334155"),
    P("style.border-radius",    "圆角半径", "画布裁剪与边框圆角（像素）",   ALG_PROP_INT,    kStyle,  "12"),
    P("style.border-width",     "边框宽度", "画布外边框线宽（像素）",       ALG_PROP_INT,    kStyle,  "1"),
    P("style.flex-grow",        "弹性占比", "父级弹性容器权重",            ALG_PROP_DOUBLE, kSGroup),
    P("style.margin",           "外边距",   "外边距（像素）",              ALG_PROP_TEXT,   kStyle),
};

constexpr alg_prop_meta kMenuBarProps[] = {
    P("name",                  "名称",       "唯一组件名",                                            ALG_PROP_TEXT,  kDesign),
    P("items",                 "菜单定义",   "格式：分组:项1(Ctrl+N),项2,-,项3|分组2:项A",             ALG_PROP_TEXT,  0,       "文件:新建(Ctrl+N),打开(Ctrl+O),-,退出|编辑:撤销(Ctrl+Z),重做(Ctrl+Y)|帮助:关于"),
    P("last-id",               "最近菜单ID", "最近一次点击触发的菜单项序号（只读）",                   ALG_PROP_INT,   ALG_PROP_FLAG_READONLY, "-1"),
    P("last-text",             "最近菜单项", "最近一次点击触发的菜单项标题（只读）",                   ALG_PROP_TEXT,  ALG_PROP_FLAG_READONLY, ""),
    P("class",                 "样式类",     "CSS 类名",                                              ALG_PROP_TEXT,  kDesign),
    P("visible",               "可视",       "是否可见",                                              ALG_PROP_BOOL,  0,       "1"),
    P("style.menu-bar-bg",     "背景颜色",   "菜单栏底色",                                            ALG_PROP_COLOR, kSGroup),
    P("style.menu-bar-text",   "文字颜色",   "菜单栏按钮文字色",                                      ALG_PROP_COLOR, kStyle),
    P("style.menu-bar-hover",  "悬停底色",   "鼠标悬停底色",                                          ALG_PROP_COLOR, kStyle),
    P("style.menu-bar-line",   "底部分隔线", "菜单栏底缘 1px 细线颜色",                               ALG_PROP_COLOR, kStyle),
    P("style.margin",          "外边距",     "外边距（像素）",                                        ALG_PROP_TEXT,  kStyle),
};

constexpr alg_prop_meta kToolbarProps[] = {
    P("name",                    "名称",       "唯一组件名",                                        ALG_PROP_TEXT,  kDesign),
    P("items",                   "按钮项",     "以 | 分隔；- 为分隔线，> 为弹簧，*前缀为可勾选按钮", ALG_PROP_TEXT,  0,       "新建|打开|保存|-|撤销|重做|>|设置"),
    P("last-command",            "最近命令号", "最近一次点击触发的工具按钮命令号（只读）",           ALG_PROP_INT,   ALG_PROP_FLAG_READONLY, "0"),
    P("last-text",               "最近按钮",   "最近一次点击触发的工具按钮标题（只读）",             ALG_PROP_TEXT,  ALG_PROP_FLAG_READONLY, ""),
    P("class",                   "样式类",     "CSS 类名",                                          ALG_PROP_TEXT,  kDesign),
    P("visible",                 "可视",       "是否可见",                                          ALG_PROP_BOOL,  0,       "1"),
    P("style.bar-bg",            "背景颜色",   "工具条背景颜色",                                    ALG_PROP_COLOR, kSGroup),
    P("style.bar-text",          "文字颜色",   "工具按钮文字颜色",                                  ALG_PROP_COLOR, kStyle),
    P("style.bar-hover",         "悬停底色",   "工具按钮悬停底色",                                  ALG_PROP_COLOR, kStyle),
    P("style.bar-line",          "底部分隔线", "工具条底边线颜色",                                  ALG_PROP_COLOR, kStyle),
    P("style.margin",            "外边距",     "外边距（像素）",                                    ALG_PROP_TEXT,  kStyle),
};

constexpr alg_prop_meta kStatusBarProps[] = {
    P("name",                        "名称",     "唯一组件名",                                        ALG_PROP_TEXT,  kDesign),
    P("panels",                      "面板项",   "以 | 分隔；“文字:宽度”定宽，省略宽度为弹性面板",     ALG_PROP_TEXT,  0,       "就绪|UTF-8:72|100%:64"),
    P("simple-mode",                 "单格模式", "开启后整条状态栏显示单格提示文本",                   ALG_PROP_BOOL,  0,       "0"),
    P("simple-text",                 "单格文本", "单格模式下显示的状态文本",                           ALG_PROP_TEXT,  0,       ""),
    P("last-panel",                  "最近面板", "最近一次点击的状态栏面板索引（只读）",               ALG_PROP_INT,   ALG_PROP_FLAG_READONLY, "-1"),
    P("style.statusbar-size-grip",   "缩放握把", "在右下角显示窗口缩放握把",                           ALG_PROP_BOOL,  kStyle,  "1"),
    P("class",                       "样式类",   "CSS 类名",                                          ALG_PROP_TEXT,  kDesign),
    P("visible",                     "可视",     "是否可见",                                          ALG_PROP_BOOL,  0,       "1"),
    P("style.bar-bg",                "背景颜色", "状态条背景颜色",                                    ALG_PROP_COLOR, kSGroup),
    P("style.bar-text",              "文字颜色", "状态条文字颜色",                                    ALG_PROP_COLOR, kStyle),
    P("style.bar-line",              "分隔线色", "面板间竖分隔线颜色",                                ALG_PROP_COLOR, kStyle),
    P("style.margin",                "外边距",   "外边距（像素）",                                    ALG_PROP_TEXT,  kStyle),
};

// --- 事件表 ---
constexpr alg_event_arg_meta kChecked[] = {{"是否选中", ALG_EVENT_BOOL}};
constexpr alg_event_arg_meta kSwitchOn[] = {{"是否开启", ALG_EVENT_BOOL}};
constexpr alg_event_arg_meta kIndex[] = {{"索引", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kValue[] = {{"当前值", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kDelta[] = {{"增量", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kPosition[] = {{"当前位置", ALG_EVENT_DOUBLE}};
constexpr alg_event_arg_meta kLink[] = {{"索引", ALG_EVENT_INT}, {"网址", ALG_EVENT_TEXT}};
constexpr alg_event_arg_meta kGroupChange[] = {{"分组索引", ALG_EVENT_INT}, {"是否展开", ALG_EVENT_BOOL}};
constexpr alg_event_arg_meta kMenuItem[] = {{"分组标识", ALG_EVENT_INT}, {"项目标识", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kDate[] = {{"年", ALG_EVENT_INT}, {"月", ALG_EVENT_INT}, {"日", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kHotkey[] = {{"修饰键", ALG_EVENT_INT}, {"键码", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kIp[] = {{"第一段", ALG_EVENT_INT}, {"第二段", ALG_EVENT_INT},
                                     {"第三段", ALG_EVENT_INT}, {"第四段", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kColor[] = {{"红", ALG_EVENT_INT}, {"绿", ALG_EVENT_INT},
                                        {"蓝", ALG_EVENT_INT}, {"不透明度", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kRow[] = {{"行号", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kCellEdit[] = {{"行号", ALG_EVENT_INT}, {"列号", ALG_EVENT_INT}, {"新内容", ALG_EVENT_TEXT}};
constexpr alg_event_arg_meta kNode[] = {{"节点标识", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kMarker[] = {{"标记标识", ALG_EVENT_INT}, {"位置", ALG_EVENT_DOUBLE}};
constexpr alg_event_arg_meta kSize[] = {{"行数", ALG_EVENT_INT}, {"列数", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kMenuPick[] = {{"菜单标识", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kCommand[] = {{"命令号", ALG_EVENT_INT}};
constexpr alg_event_arg_meta kPanel[] = {{"面板索引", ALG_EVENT_INT}, {"单击类型", ALG_EVENT_INT}};

constexpr EventTable kEvClick       = { E("click",    "被单击",       "单击组件时触发") };
constexpr EventTable kEvEditChange  = { E("change",   "内容被改变",   "输入或修改内容后触发") };
constexpr EventTable kEvCheckSel    = { E("change",   "被选择",       "选中状态改变时触发", kChecked) };
constexpr EventTable kEvSwitchChg   = { E("change",   "状态被改变",   "开关开启或关闭时触发", kSwitchOn) };
constexpr EventTable kEvSliderChg   = { E("change",   "位置被改变",   "滑块位置发生变化时触发", kPosition) };
constexpr EventTable kEvComboSel    = { E("change",   "列表项被选择", "切换下拉列表选中项时触发", kIndex) };
constexpr EventTable kEvNumber      = {
    E("change", "内容被改变", "当前数值变化时触发", kValue),
    E("delta",  "即将增减", "按键、滚轮或箭头调整数值前触发，返回真取消本次调整", kDelta, ALG_EVENT_BOOL),
};
constexpr EventTable kEvLinkAct     = { E("activate", "链接被点击",   "单击或回车激活超链接时触发", kLink) };
constexpr EventTable kEvImgChg      = { E("change",   "翻页被改变",   "幻灯片翻页切换图片时触发", kIndex) };
constexpr EventTable kEvSplitBtn    = {
    E("click",    "被单击",     "点击主按钮区时触发"),
    E("dropdown", "下拉被单击", "点击右侧下拉箭头区时触发"),
};
constexpr EventTable kEvTabChg      = { E("change", "页被切换", "用户切换当前选项卡页时触发", kIndex) };
constexpr EventTable kEvSegmented   = { E("change", "被选择", "切换当前选项时触发", kIndex) };
constexpr EventTable kEvAccChg      = { E("change", "分组被切换", "手风琴分组展开或收起时触发", kGroupChange) };
constexpr EventTable kEvRollMenu    = {
    E("select", "项目被选择", "卷帘菜单选中项变化时触发", kMenuItem),
    E("click",  "项目被单击", "单击卷帘菜单项时触发", kMenuItem),
};
constexpr EventTable kEvDateChg     = { E("change", "日期被改变", "选中日期发生变化时触发", kDate) };
constexpr EventTable kEvCalendar    = {
    E("change",   "日期被改变", "月历选中日期变化时触发", kDate),
    E("activate", "日期被选中", "用户点击或回车确认日期时触发", kDate),
};
constexpr EventTable kEvHotkey      = { E("change", "内容被改变", "组合键变化时触发", kHotkey) };
constexpr EventTable kEvIp          = { E("change", "内容被改变", "地址变化时触发", kIp) };
constexpr EventTable kEvColorPick   = {
    E("change", "颜色被改变", "预览颜色变化时实时触发", kColor),
    E("commit", "颜色被确定", "确认选定最终颜色时触发", kColor),
};
constexpr EventTable kEvListView    = {
    E("select",    "列表项被选择", "列表选中行发生变化时触发", kRow),
    E("activate",  "被双击",       "双击列表项或按回车激活时触发", kRow),
    E("cell-edit", "单元格被编辑", "电子表格模式下提交单元格编辑时触发", kCellEdit),
};
constexpr EventTable kEvTree        = {
    E("select",   "项目被选择", "树型框选中节点变化时触发", kNode),
    E("activate", "项目被激活", "点击或回车激活树节点时触发，返回真表示已处理", kNode, ALG_EVENT_BOOL),
};
constexpr EventTable kEvVectorChg   = { E("change", "图形被改变", "选中、移动或变换图元后触发", kIndex) };
constexpr EventTable kEvSheetTabs   = {
    E("change", "工作表被切换", "用户切换当前工作表标签时触发", kIndex),
    E("add",    "新建工作表",   "点击右侧加号新建工作表时触发"),
};
constexpr EventTable kEvRulerChg    = { E("change", "标记被移动", "拖动标尺缩进或边界游标时触发", kMarker) };
constexpr EventTable kEvMatrixPick  = { E("pick", "网格被选中", "用户点击确认行列尺寸时触发", kSize) };
constexpr EventTable kEvPaintBox    = {
    E("paint",         "被重绘",   "画布需要重绘时触发（也支持异步协程直接调用画布_开始绘制/提交绘制）"),
    E("pointer_down",  "指针按下", "鼠标左键或触点在画布内按下时触发"),
    E("pointer_move",  "指针移动", "指针在画布内移动时触发"),
    E("pointer_up",    "指针抬起", "指针在画布内抬起时触发"),
    E("pointer_leave", "指针离开", "指针离开画布区域时触发"),
    E("wheel",         "滚轮滚动", "在画布内滚动滚轮时触发"),
    E("double_click",  "被双击",   "左键双击画布时触发"),
};
constexpr EventTable kEvMenuBar    = { E("pick",    "菜单项被选择", "点击菜单栏下任意菜单项时触发", kMenuPick) };
constexpr EventTable kEvToolbar    = { E("command", "按钮被单击",   "点击工具条按钮时触发", kCommand) };
constexpr EventTable kEvStatusBar  = { E("click",   "面板被单击",   "点击状态条面板时触发", kPanel) };

struct Builtin {
    alg_widget_class_meta meta;
    const alg_event_signature* signatures;
};

template <size_t NP, size_t NE>
constexpr Builtin make_meta(const char* cls, const char* sh, const char* disp,
                                          const char* cat, const char* explain,
                                          float w, float h, uint32_t flags,
                                          const alg_prop_meta (&props)[NP],
                                          const EventTable<NE>& events,
                                          alg_reflect_set_prop_fn set_fn = nullptr,
                                          alg_reflect_get_prop_fn get_fn = nullptr,
                                          alg_reflect_bind_event_fn bind_fn = nullptr) {
    return {{sizeof(alg_widget_class_meta), cls, sh, disp, cat, explain, w, h,
            flags | ALG_CLASS_META_DESIGNABLE,
            props, static_cast<int32_t>(NP), events.meta, static_cast<int32_t>(NE),
            set_fn, get_fn, bind_fn, nullptr}, events.signatures};
}

template <size_t NP>
constexpr Builtin make_meta_no_ev(const char* cls, const char* sh, const char* disp,
                                                const char* cat, const char* explain,
                                                float w, float h, uint32_t flags,
                                                const alg_prop_meta (&props)[NP],
                                                alg_reflect_set_prop_fn set_fn = nullptr,
                                                alg_reflect_get_prop_fn get_fn = nullptr,
                                                alg_reflect_bind_event_fn bind_fn = nullptr) {
    return {{sizeof(alg_widget_class_meta), cls, sh, disp, cat, explain, w, h,
            flags | ALG_CLASS_META_DESIGNABLE,
            props, static_cast<int32_t>(NP), nullptr, 0,
            set_fn, get_fn, bind_fn, nullptr}, nullptr};
}

constexpr Builtin kBuiltins[] = {
    // 0..12：原有 13 个核心组件（严格保持顺序与短名）
    make_meta_no_ev("container",               "container",       "容器",       "布局", "跨平台布局容器（支持自由/纵向/横向/网格/锚点布局）", 180, 120, ALG_CLASS_META_CONTAINER, kContainerProps),
    make_meta_no_ev("label",                   "label",           "标签",       "基础", "AlGUI 文本标签",                                   120, 28,  0,                        kLabelProps),
    make_meta      ("button",                  "button",          "按钮",       "基础", "AlGUI 按钮",                                       104, 36,  0,                        kButtonProps,         kEvClick,      nullptr,           nullptr,          button_bind),
    make_meta      (ALGUI_CLASS_EDIT_BOX,      "edit_box",        "编辑框",     "输入", "AlGUI 单行/多行/密码/搜索编辑框",                   160, 32,  0,                        kEditProps,           kEvEditChange, nullptr,           nullptr,          edit_bind),
    make_meta      (ALGUI_CLASS_CHECK_BOX,     "check_box",       "选择框",     "输入", "AlGUI 复选框",                                     110, 28,  0,                        kCheckProps,          kEvCheckSel,   check_set,         check_get,        check_bind),
    make_meta      (ALGUI_CLASS_SWITCH,        "switch",          "开关",       "输入", "AlGUI 现代滑动开关（支持标准胶囊与日夜切换形态）",   54,  28,  0,                        kSwitchProps,         kEvSwitchChg,  switch_set,        switch_get,       switch_bind),
    make_meta      (ALGUI_CLASS_RADIO,         "radio",           "单选框",     "输入", "AlGUI 分组互斥单选框",                             110, 28,  0,                        kRadioProps,          kEvCheckSel,   radio_set,         radio_get,        radio_bind),
    make_meta_no_ev(ALGUI_CLASS_PROGRESS_BAR,  "progress_bar",    "进度条",     "展示", "AlGUI 进度条",                                     180, 22,  0,                        kProgressProps,                      progress_set,      progress_get),
    make_meta      (ALGUI_CLASS_SLIDER,        "slider",          "滑块条",     "输入", "AlGUI 横向/竖向滑块条",                            180, 28,  0,                        kSliderProps,         kEvSliderChg,  slider_set,        slider_get,       slider_bind),
    make_meta      (ALGUI_CLASS_COMBO_BOX,     "combo_box",       "组合框",     "输入", "AlGUI 下拉组合框",                                 150, 32,  0,                        kComboProps,          kEvComboSel,   combo_set,         combo_get,        combo_bind),
    make_meta      (ALGUI_CLASS_NUMBER_BOX,    "number_box",      "数字框",     "输入", "AlGUI 整数微调数字框",                             120, 32,  0,                        kNumberProps,         kEvNumber,     number_set,        number_get,       number_bind),
    make_meta_no_ev(ALGUI_CLASS_GROUP_BOX,     "group_box",       "分组框",     "布局", "AlGUI 带标题分组框容器",                           200, 130, ALG_CLASS_META_CONTAINER, kGroupProps),
    make_meta      (ALGUI_CLASS_HYPERLINK,     "hyperlink",       "超链接",     "基础", "AlGUI 富标记超链接标签",                           140, 28,  0,                        kHyperlinkProps,      kEvLinkAct,    hyperlink_set,     hyperlink_get,    hyperlink_bind),

    // 13..36：新增 24 个跨平台高频标准组件（全部自动进入支持库、设计器与编译器）
    make_meta      (ALGUI_CLASS_IMAGE_VIEW,     "image_view",      "图片框",     "展示", "跨平台图片与幻灯片展示组件（支持 PNG/JPEG/SVG）",  160, 120, 0,                        kImageViewProps,      kEvImgChg,     image_view_set,    image_view_get,   image_view_bind),
    make_meta      (ALGUI_CLASS_ICON_BUTTON,    "icon_button",     "图标按钮",   "基础", "带图标与文字对齐的跨平台按钮",                     116, 36,  0,                        kIconBtnProps,        kEvClick,      icon_btn_set,      icon_btn_get,     button_bind),
    make_meta      (ALGUI_CLASS_SPLIT_BUTTON,   "split_button",    "分体按钮",   "基础", "主操作与右侧下拉箭头分离的双功能按钮",              128, 34,  0,                        kSplitBtnProps,       kEvSplitBtn,   split_btn_set,     nullptr,          split_btn_bind),
    make_meta_no_ev(ALGUI_CLASS_SCROLL_VIEW,    "scroll_view",     "滚动视图",   "布局", "带平滑滚动条的跨平台滚动容器",                     220, 160, ALG_CLASS_META_CONTAINER, kScrollViewProps),
    make_meta      (ALGUI_CLASS_TAB,            "tab",             "选项卡",     "导航", "支持四向停靠与多种现代风格的多页选项卡",           280, 180, ALG_CLASS_META_CONTAINER, kTabProps,            kEvTabChg,     tab_set,           tab_get,          tab_bind),
    make_meta      (ALGUI_CLASS_SEGMENTED,      "segmented",       "分段选择器", "导航", "带滑动高亮胶囊的多段互斥选择器",                   220, 34,  0,                        kSegmentedProps,      kEvSegmented,  segmented_set,     segmented_get,    segmented_bind),
    make_meta_no_ev(ALGUI_CLASS_SPLITTER,       "splitter",        "分割条",     "布局", "可拖拽调整比例的水平/竖直分割面板容器",            260, 160, ALG_CLASS_META_CONTAINER, kSplitterProps,                      splitter_set,      splitter_get),
    make_meta      (ALGUI_CLASS_ACCORDION,      "accordion",       "手风琴",     "导航", "带动画展开/收起的多分组折叠侧栏",                  220, 180, 0,                        kAccordionProps,      kEvAccChg,     accordion_set,     accordion_get,    accordion_bind),
    make_meta      (ALGUI_CLASS_ROLL_MENU,      "roll_menu",       "卷帘菜单",   "导航", "支持普通与 Outlook 模式的分组导航菜单",            200, 220, 0,                        kRollMenuProps,       kEvRollMenu,   roll_menu_set,     roll_menu_get,    roll_menu_bind),
    make_meta_no_ev(ALGUI_CLASS_CIRCLE_PROGRESS,"circle_progress", "环形进度",   "展示", "带中心百分比显示的环形进度指示器",                 92,  92,  0,                        kCircleProgressProps,                circle_set,        circle_get),
    make_meta_no_ev(ALGUI_CLASS_SPINNER,        "spinner",         "加载指示器", "展示", "流畅逐帧旋转的加载等待指示器",                     48,  48,  0,                        kSpinnerProps),
    make_meta      (ALGUI_CLASS_DATE_BOX,       "date_box",        "日期框",     "输入", "可弹出月历选择的跨平台日期输入框",                 156, 32,  0,                        kDateBoxProps,        kEvDateChg,    date_box_set,      date_box_get,     date_box_bind),
    make_meta      (ALGUI_CLASS_CALENDAR,       "calendar",        "月历",       "输入", "支持键盘与鼠标导航的跨平台月历组件",               248, 224, 0,                        kCalendarProps,       kEvCalendar,   calendar_set,      calendar_get,     calendar_bind),
    make_meta      (ALGUI_CLASS_HOTKEY_BOX,     "hotkey_box",      "热键框",     "输入", "捕获组合快捷键的输入框",                           156, 32,  0,                        kHotkeyProps,         kEvHotkey,     nullptr,           hotkey_get,       hotkey_bind),
    make_meta      (ALGUI_CLASS_IP_ADDRESS,     "ip_address",      "IP地址框",   "输入", "四段式 IPv4 地址专用输入框",                       180, 32,  0,                        kIpAddressProps,      kEvIp,         ip_set,            ip_get,           ip_bind),
    make_meta      (ALGUI_CLASS_COLOR_PICKER,   "color_picker",    "颜色选择器", "输入", "带色板与 HSV 取色弹层的取色器",                    120, 32,  0,                        kColorPickerProps,    kEvColorPick,  color_picker_set,  color_picker_get, color_picker_bind),
    make_meta      (ALGUI_CLASS_LIST_VIEW,      "list_view",       "列表框",     "数据", "支持报表/列表/图标/平铺四视图与电子表格网格（冻结列/自动填充柄/TSV剪贴板/撤销）", 260, 168, 0, kListViewProps, kEvListView, list_view_set, list_view_get, list_view_bind),
    make_meta      (ALGUI_CLASS_TREE,           "tree",            "树型框",     "数据", "支持折叠展开与复选框的树状层级视图",               200, 180, 0,                        kTreeProps,           kEvTree,       tree_set,          tree_get,         tree_bind),
    make_meta_no_ev(ALGUI_CLASS_RICH_TEXT,      "rich_text",       "富文本框",   "输入", "支持多段与富文本格式的跨平台编辑器",               240, 140, 0,                        kRichTextProps,                      rich_text_set,     rich_text_get),
    make_meta_no_ev(ALGUI_CLASS_LINE_CHART,     "line_chart",      "折线图",     "图表", "带网格与面积填充的矢量折线趋势图",                 260, 160, 0,                        kLineChartProps,                     line_chart_set,    line_chart_get),
    make_meta_no_ev(ALGUI_CLASS_BAR_CHART,      "bar_chart",       "柱状图",     "图表", "支持堆叠与立体深度的分类柱状图",                   260, 160, 0,                        kBarChartProps,                      bar_chart_set,     bar_chart_get),
    make_meta_no_ev(ALGUI_CLASS_PIE_CHART,      "pie_chart",       "饼图",       "图表", "支持实心/环形/立体深度的比例饼图",                 220, 180, 0,                        kPieChartProps,                      pie_chart_set,     nullptr),
    make_meta_no_ev(ALGUI_CLASS_ART_TEXT,       "art_text",        "艺术字",     "展示", "支持特效与弧形路径的矢量艺术字",                   200, 56,  0,                        kArtTextProps,                       art_text_set,      nullptr),
    make_meta_no_ev(ALGUI_CLASS_SEAL_STAMP,     "seal_stamp",      "电子印章",   "展示", "支持圆形/椭圆/矩形与五角星的矢量电子印章",         120, 120, 0,                        kSealStampProps,                     seal_stamp_set,    nullptr),

    // 37..42：工业级办公报表、矢量画布与独立滚动条套件
    make_meta_no_ev(ALGUI_CLASS_SLASH_TABLE,    "slash_table",     "报表表格",   "办公", "工业级办公报表（双线/三线拐角斜接复合边框 + 中文斜线表头 + 底纹）", 320, 176, 0, kSlashTableProps,                   slash_table_set,   slash_table_get),
    make_meta      (ALGUI_CLASS_VECTOR_CANVAS,  "vector_canvas",   "矢量画布",   "办公", "跨平台工业级矢量画板与流程图编辑器（8向缩放/旋转手柄/网格磁吸）",   280, 160, 0, kVectorCanvasProps, kEvVectorChg,   vector_canvas_set, vector_canvas_get, vector_canvas_bind),
    make_meta      (ALGUI_CLASS_SHEET_TABS,     "sheet_tabs",      "工作表标签", "办公", "电子表格底部梯形多工作表标签栏（支持新建页签与分割比例）",         300, 28,  0, kSheetTabsProps,    kEvSheetTabs,   sheet_tabs_set,    sheet_tabs_get,    sheet_tabs_bind),
    make_meta      (ALGUI_CLASS_RULER,          "ruler",           "刻度标尺",   "办公", "自适应办公刻度标尺（px/mm/cm/in/pt 切换与实时游标线）",            280, 28,  0, kRulerProps,        kEvRulerChg,    ruler_set,         ruler_get,         ruler_bind),
    make_meta      (ALGUI_CLASS_SCROLLBAR,      "scrollbar",       "滚动条",     "布局", "独立水平/竖直跨平台滚动条（支持自定义滑块与轨道配色）",            16,  140, 0, kScrollbarProps,    kEvSliderChg,   scrollbar_set,     scrollbar_get,     scrollbar_bind),
    make_meta      (ALGUI_CLASS_MATRIX_PICKER,  "matrix_picker",   "矩阵选择器", "办公", "所见即所得行列网格尺寸选择器（办公插入表格同款）",                 176, 148, 0, kMatrixPickerProps, kEvMatrixPick,  matrix_picker_set, matrix_picker_get, matrix_picker_bind),
    make_meta      (ALGUI_CLASS_PAINT_BOX,      "paint_box",       "自绘画布",   "展示", "跨平台高性能自定义绘制与微交互动画画布（支持 Skia 路径/滤镜/3D 与异步帧循环）", 320, 200, 0, kPaintBoxProps, kEvPaintBox, paint_box_set, paint_box_get, paint_box_bind),

    // 44..46：桌面标准菜单栏、工具条与状态条（全反射驱动）
    make_meta      (ALGUI_CLASS_MENU_BAR,       "menu_bar",        "菜单栏",     "导航", "跨平台桌面顶栏多级下拉菜单（支持快捷键提示、勾选与分隔线）",       420, 30,  0, kMenuBarProps,  kEvMenuBar,  menu_bar_set,   menu_bar_get,   menu_bar_bind),
    make_meta      (ALGUI_CLASS_TOOLBAR,        "toolbar",         "工具条",     "导航", "跨平台桌面工具栏（支持按钮、可勾选状态、分隔线、弹簧与溢出菜单）", 420, 34,  0, kToolbarProps,  kEvToolbar,  toolbar_set,    toolbar_get,    toolbar_bind),
    make_meta      (ALGUI_CLASS_STATUSBAR,      "status_bar",      "状态条",     "导航", "跨平台底部多面板状态栏（支持定宽/弹性分栏、单格模式与缩放握把）", 420, 26,  0, kStatusBarProps,kEvStatusBar,status_bar_set, status_bar_get, status_bar_bind),

    // 47..48：开箱即用的跨平台农历日期框与农历月历（复用日历渲染内核，暴露全套公农历属性）
    make_meta      (ALGUI_CLASS_LUNAR_DATE_BOX, "lunar_date_box",  "农历日期框", "输入", "开箱即用的跨平台农历下拉选择框（支持干支、属相、节气、节日与自定义格式化文本）", 248, 34,  0, kLunarDateBoxProps,  kEvDateChg,  date_box_set, date_box_get, date_box_bind),
    make_meta      (ALGUI_CLASS_LUNAR_CALENDAR, "lunar_calendar",  "农历月历",   "输入", "开箱即用的跨平台双行农历月历（内置 1900-2100 农历、干支生肖、二十四节气与节日）", 268, 268, 0, kLunarCalendarProps, kEvCalendar, calendar_set, calendar_get, calendar_bind),
    make_meta_no_ev(ALGUI_CLASS_PAGE_HOST, "page_host", "页面容器", "布局", "挂载页面，管理切换动画、焦点和返回手势", 320, 420, ALG_CLASS_META_CONTAINER, kPageHostProps),
};

constexpr int32_t kBuiltinCount = static_cast<int32_t>(sizeof(kBuiltins) / sizeof(kBuiltins[0]));

std::string_view strip_prefix(std::string_view s) {
    if (s.starts_with("algui.")) s.remove_prefix(6);
    return s;
}

const Builtin* find_builtin(std::string_view q) {
    const auto sq = strip_prefix(q);
    for (const auto& entry : kBuiltins) {
        const auto& m = entry.meta;
        if (q == m.class_name_utf8 || q == m.short_name_utf8 || q == m.display_name_utf8 || sq == m.short_name_utf8)
            return &entry;
    }
    if (sq == "column" || sq == "row" || sq == "grid" || sq == "anchor" || sq == "box" || sq == "div")
        return &kBuiltins[0];
    return nullptr;
}

} // namespace

bool algui_builtin_event_signature(const char* name, const char* event, alg_event_signature& out) {
    const auto* entry = find_builtin(name);
    if (!entry) return false;
    for (int32_t i = 0; i < entry->meta.event_count; ++i) {
        const auto& ev = entry->meta.events[i];
        if (std::strcmp(event, ev.key_utf8) == 0 || std::strcmp(event, ev.label_utf8) == 0) {
            out = entry->signatures[i];
            return true;
        }
    }
    return false;
}

extern "C" {

int32_t ALG_CALL alg_widget_meta_builtin_count(void) {
    return kBuiltinCount;
}

int32_t ALG_CALL alg_widget_meta_builtin_at(int32_t index, alg_widget_class_meta* out_meta) {
    if (!out_meta || index < 0 || index >= kBuiltinCount) return 0;
    *out_meta = kBuiltins[index].meta;
    return 1;
}

int32_t ALG_CALL alg_widget_meta_builtin_find(const char* name_utf8, alg_widget_class_meta* out_meta) {
    if (!name_utf8 || !*name_utf8 || !out_meta) return 0;
    const auto* entry = find_builtin(name_utf8);
    if (!entry) return 0;
    *out_meta = entry->meta;
    return 1;
}

int32_t ALG_CALL algui_reflect_register_builtins(alg_engine engine) {
    if (engine == 0) return 0;
    int32_t count = 0;
    for (const auto& entry : kBuiltins) {
        const auto& m = entry.meta;
        if (!alg_widget_meta_register(engine, &m)) continue;
        bool ok = true;
        for (int32_t j = 0; j < m.event_count; ++j) {
            const auto& sig = entry.signatures[j];
            if (!sig.arg_count && sig.result_kind == ALG_EVENT_VOID) continue;
            if (!alg_widget_meta_register_event_signature(engine, m.class_name_utf8, m.events[j].key_utf8, &sig))
                ok = false;
        }
        if (ok) ++count;
    }
    return count;
}

} // extern "C"

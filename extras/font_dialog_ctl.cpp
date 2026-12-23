#include <algui/algui.h>
#include <algui/algui_extras.h>

#include "shared/abi_size.h"
#include "shared/surface_color.h"

#include <cstdio>
#include <cstring>

namespace {

constexpr uint32_t kFdMagic = 0x46444C47u;   // 'FDLG'

constexpr int kDuX = 7;    ///< 96 DPI 下的基准字符宽度
constexpr int kDuY = 16;   ///< cyChar（同上，= tmHeight）

// 四舍五入，恰好一半时取远离零的值。
constexpr int mul_div(int v, int num, int den) { return (v * num + den / 2) / den; }
constexpr float xdu(int du) { return static_cast<float>(mul_div(du, kDuX, 4)); }
constexpr float ydu(int du) { return static_cast<float>(mul_div(du, kDuY, 8)); }

constexpr float kDlgFontSize = 11.0f;                      ///< 8pt @96DPI
constexpr const char* kDlgFontFamily = "Microsoft YaHei UI";
constexpr float kRowH = static_cast<float>(kDuY > 12 ? kDuY : 12);

// 对话单位换算目标，algui_font_dialog_measure 和布局都读这里
constexpr int kClientDuW = 287;
constexpr int kClientDuH = 196;
constexpr int kClientW = mul_div(kClientDuW, kDuX, 4);     // 502
constexpr int kClientH = mul_div(kClientDuH, kDuY, 8);     // 392

constexpr alg_color kFaceColor{236, 233, 216, 255};

struct FdStrings {
    const char* font;
    const char* style;
    const char* size;
    const char* effects;
    const char* strikeout;
    const char* underline;
    const char* color;
    const char* sample;
    const char* script;
    const char* ok;
    const char* cancel;
    const char* apply;
    const char* help;
    const char* no_script;
    const char* style_regular;
    const char* style_bold;
    const char* style_italic;
    const char* style_bold_italic;
    const char* synth;
    const char* truetype;
    const char* tt_opentype;
    const char* ps_opentype;
    const char* type1;
    const char* gdi_font;
};

const FdStrings kStr = {
    /*font*/ "字体(&F):",
    /*style*/ "字形(&Y):",
    /*size*/ "大小(&S):",
    /*effects*/ "效果",
    /*strikeout*/ "删除线(&K)",
    /*underline*/ "下划线(&U)",
    /*color*/ "颜色(&C):",
    /*sample*/ "示例",
    /*script*/ "脚本(&R):",
    /*ok*/ "确定",
    /*cancel*/ "取消",
    /*apply*/ "应用(&A)",
    /*help*/ "帮助(&H)",
    /*no_script*/ "(无)",
    /*style_regular*/ "常规",
    /*style_bold*/ "粗体",
    /*style_italic*/ "倾斜",
    /*style_bold_italic*/ "粗体 倾斜",
    /*synth*/ "此字体样式为显示时的模拟效果。打印时将使用最接近的匹配样式。",
    /*truetype*/ "这是 TrueType 字体。打印机和屏幕将使用相同的字体。",
    /*tt_opentype*/ "这是 OpenType 字体。打印机和屏幕将使用相同的字体。",
    /*ps_opentype*/ "这是 OpenType 字体。打印机和屏幕将使用相同的字体。",
    /*type1*/ "这是 PostScript 字体。打印机和屏幕将使用相同的字体。",
    /*gdi_font*/ "这是屏幕字体。打印时将使用最接近的打印机字体。",
};

// 颜色值与下拉列表的顺序一致。
constexpr int kColorCount = 16;
const char* const kColorNames[kColorCount] = {
    "黑色", "栗色", "绿色", "橄榄色", "藏青色", "紫色", "青色", "灰色",
    "银色", "红色", "鲜绿色", "黄色", "蓝色", "紫红色", "浅蓝色", "白色"};
const alg_color kColors[kColorCount] = {
    {0, 0, 0, 255},       {128, 0, 0, 255},     {0, 128, 0, 255},     {128, 128, 0, 255},
    {0, 0, 128, 255},     {128, 0, 128, 255},   {0, 128, 128, 255},   {128, 128, 128, 255},
    {192, 192, 192, 255}, {255, 0, 0, 255},     {0, 255, 0, 255},     {255, 255, 0, 255},
    {0, 0, 255, 255},     {255, 0, 255, 255},   {0, 255, 255, 255},   {255, 255, 255, 255}};

// 中文字号。
struct FdZihao { const char* name; int size; int size_fr; };
constexpr int kZihaoCount = 16;
const FdZihao kZihao[kZihaoCount] = {
    {"八号", 5, 0},  {"七号", 5, 5},  {"小六", 6, 5},  {"六号", 7, 5},
    {"小五", 9, 0},  {"五号", 10, 5}, {"小四", 12, 0}, {"四号", 14, 0},
    {"小三", 15, 0}, {"三号", 16, 0}, {"小二", 18, 0}, {"二号", 22, 0},
    {"小一", 24, 0}, {"一号", 26, 0}, {"小初", 36, 0}, {"初号", 42, 0}};

// 可缩放字体的预设字号。
constexpr int kFixedCount = 16;
const int kFixedPoints[kFixedCount] = {8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72};

constexpr int kDefPointSize = 10;

struct FdSize { char name[12]; int32_t tenth; };

struct FontDialogState {
    uint32_t magic;
    alg_font_desc desc;        ///< 当前值（工作副本；OK/APPLY 时从这里长出去）
    alg_widget list_family;
    alg_widget list_style;
    alg_widget list_size;
    alg_widget combo_color;
    alg_widget combo_script;
    alg_widget sample;
    alg_widget status;
    alg_widget check_strike;
    alg_widget check_underline;
    alg_widget btn_ok;
    alg_widget btn_cancel;
    alg_widget btn_apply;
    alg_widget btn_help;
    // 保留静态部件的句柄供布局使用。
    alg_widget label_font;
    alg_widget label_style;
    alg_widget label_size;
    alg_widget label_color;
    alg_widget label_script;
    alg_widget group_effects;
    alg_widget group_sample;
    algui_font_dialog_fn on_result;
    void* user;
    int32_t family_count;      ///< 对话框创建时的字体族数量
    int32_t style_count;       ///< 当前字形列表行数
    int32_t size_count;        ///< 字号列表行数（建时定死，之后不变）
    int32_t suppress;          ///< 程序修改选择时抑制回调
    int32_t got_result;
    float   laid_x, laid_y;    ///< 上次布局用的原点（bounds 变了要重摆）
    float   laid_w, laid_h;
    int32_t themed;            ///< 1 = 已同步过自定义主题（避免默认经典态多写样式）
    alg_color th_bg;
    alg_color th_text;
    alg_color th_border;
    alg_color th_accent;
    alg_color th_surface;
    alg_color th_btn_bg;
};

FontDialogState* fd_of(alg_widget widget) {
    auto* s = static_cast<FontDialogState*>(alg_widget_user_data(widget));
    if (s == nullptr || s->magic != kFdMagic) return nullptr;
    return s;
}

void fd_copy(char* dst, size_t cap, const char* src) {
    if (dst == nullptr || cap == 0) return;
    if (src == nullptr) { dst[0] = '\0'; return; }
    std::snprintf(dst, cap, "%s", src);
}

// 字体族名中的 ASCII 字母不区分大小写。
bool fd_name_eq(const char* a, const char* b) {
    if (a == nullptr || b == nullptr) return false;
    for (; *a != '\0' && *b != '\0'; ++a, ++b) {
        unsigned ca = static_cast<unsigned char>(*a);
        unsigned cb = static_cast<unsigned char>(*b);
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return *a == *b;
}

// 子控件独立排版，需逐个设置字体。
void fd_apply_font(alg_widget w) {
    if (w == 0) return;
    alg_widget_set_font_family(w, kDlgFontFamily);
    alg_widget_set_font_size(w, kDlgFontSize);
}

int fd_build_sizes(uint32_t flags, int32_t min_pt, int32_t max_pt, FdSize* out, int cap) {
    int n = 0;
    const bool limit = (flags & ALG_FONT_LIMIT_SIZE) != 0;
    auto push = [&](const char* name, int32_t tenth) {
        if (n >= cap) return;
        std::snprintf(out[n].name, sizeof(out[n].name), "%s", name);
        out[n].tenth = tenth;
        ++n;
    };
    // 中文字号按十分之一磅升序排列。
    if ((flags & ALG_FONT_CHINESE_SIZE) != 0) {
        for (int i = 0; i < kZihaoCount; ++i) {
            if (limit && (kZihao[i].size > max_pt || kZihao[i].size < min_pt)) continue;
            push(kZihao[i].name, kZihao[i].size * 10 + kZihao[i].size_fr);
        }
    }
    // 有序插入预设字号，跳过相同值。
    for (int i = 0; i < kFixedCount; ++i) {
        const int pts = kFixedPoints[i];
        if (limit && (pts > max_pt || pts < min_pt)) continue;
        const int32_t tenth = pts * 10;
        int at = 0;
        while (at < n && out[at].tenth <= tenth) ++at;
        if (at > 0 && out[at - 1].tenth == tenth) continue;   // 已有同值（中文档位优先）
        if (n >= cap) continue;
        char buf[12];
        std::snprintf(buf, sizeof(buf), "%d", pts);
        for (int k = n; k > at; --k) out[k] = out[k - 1];
        std::snprintf(out[at].name, sizeof(out[at].name), "%s", buf);
        out[at].tenth = tenth;
        ++n;
    }
    return n;
}

struct FdStyle {
    const char* name;
    int32_t weight;
    int32_t italic;
    int32_t simulated;   ///< 1 表示合成字形
};

int fd_build_styles(uint32_t flags, uint32_t faces, FdStyle* out, int cap) {
    struct Slot { int32_t weight; int32_t italic; uint32_t bit; const char* name; };
    const Slot slots[4] = {
        {400, 0, ALG_FONT_FACE_REGULAR, kStr.style_regular},
        {400, 1, ALG_FONT_FACE_ITALIC, kStr.style_italic},
        {700, 0, ALG_FONT_FACE_BOLD, kStr.style_bold},
        {700, 1, ALG_FONT_FACE_BOLD_ITALIC, kStr.style_bold_italic}};
    const bool no_sim = (flags & ALG_FONT_NOSIMULATIONS) != 0;
    const bool have_regular = (faces & ALG_FONT_FACE_REGULAR) != 0;

    int n = 0;
    for (int i = 0; i < 4 && n < cap; ++i) {
        const bool real = (faces & slots[i].bit) != 0;
        // 补齐缺少的字形。
        const bool synth_ok = have_regular || real;
        if (!real && (no_sim || !synth_ok)) continue;
        out[n].name = slots[i].name;
        out[n].weight = slots[i].weight;
        out[n].italic = slots[i].italic;
        out[n].simulated = real ? 0 : 1;
        ++n;
    }
    // 枚举结果为空时按初始字体合成四种样式。
    if (n == 0 && !no_sim) {
        for (int i = 0; i < 4 && n < cap; ++i) {
            out[n].name = slots[i].name;
            out[n].weight = slots[i].weight;
            out[n].italic = slots[i].italic;
            out[n].simulated = 1;
            ++n;
        }
    }
    return n;
}

const char* fd_sample_text(int32_t charset) {
    switch (charset) {
        case 128: return "Aa\xe3\x81\x82\xe3\x81\x81\xe3\x82\xa2\xe3\x82\xa1\xe5\xae\x89\xe5\xae\x87"; // SHIFTJIS
        case 129: return "\xea\xb0\x80\xeb\x82\x98\xeb\x8b\xa4" "AaBbYyZz";                              // HANGEUL
        case 130: return "\xea\xb0\x80\xeb\x82\x98\xeb\x8b\xa4" "AaBbYyZz";                              // JOHAB
        case 134: return "\xe5\xbe\xae\xe8\xbd\xaf\xe4\xb8\xad\xe6\x96\x87\xe4\xbd\x93";                 // GB2312
        case 136: return "\xe4\xb8\xad\xe6\x96\x87\xe5\xad\x97\xe5\x9e\x8b\xe8\x8c\x83\xe4\xbe\x8b";     // CHINESEBIG5
        case 2:   return "Symbol";                                                                        // SYMBOL_CHARSET
        default:  return "AaBbYyZz";
    }
}

// 控件布局。
constexpr int kX_Stc1 = 7,   kY_Stc1 = 7,   kStc1W = 40,  kStc1H = 9;
constexpr int kX_Cmb1 = 7,   kY_Cmb1 = 16,  kCmb1W = 98,  kCmb1H = 76;
constexpr int kX_Stc2 = 110, kY_Stc2 = 7,   kStc2W = 44,  kStc2H = 9;
constexpr int kX_Cmb2 = 110, kY_Cmb2 = 16,  kCmb2W = 74,  kCmb2H = 76;
constexpr int kX_Stc3 = 189, kY_Stc3 = 7,   kStc3W = 30,  kStc3H = 9;
constexpr int kX_Cmb3 = 190, kY_Cmb3 = 16,  kCmb3W = 36,  kCmb3H = 76;
constexpr int kX_Grp1 = 7,   kY_Grp1 = 97,  kGrp1W = 98,  kGrp1H = 72;
constexpr int kX_Chx1 = 13,  kY_Chx1 = 110, kChx1W = 49,  kChx1H = 10;
constexpr int kX_Chx2 = 13,  kY_Chx2 = 123, kChx2W = 51,  kChx2H = 10;
constexpr int kX_Stc4 = 13,  kY_Stc4 = 136, kStc4W = 30,  kStc4H = 9;
constexpr int kX_Cmb4 = 13,  kY_Cmb4 = 146, kCmb4W = 82;
constexpr int kX_Grp2 = 110, kY_Grp2 = 97,  kGrp2W = 116, kGrp2H = 43;
constexpr int kX_Stc5 = 118, kY_Stc5 = 111, kStc5W = 100, kStc5H = 23;
constexpr int kX_Stc6 = 7,   kY_Stc6 = 172, kStc6W = 219, kStc6H = 20;
constexpr int kX_Stc7 = 110, kY_Stc7 = 147, kStc7W = 30,  kStc7H = 9;
constexpr int kX_Cmb5 = 110, kY_Cmb5 = 157, kCmb5W = 116;
constexpr int kX_Btn = 231, kBtnW = 45, kBtnH = 14;
constexpr int kY_Ok = 16, kY_Cancel = 32, kY_Apply = 48, kY_Help = 64;

// 下拉列表收起时只显示首行。
constexpr int kComboClosedH = kDuY + 6;

constexpr alg_color kGroupTitleColor{0, 0, 0, 255};
constexpr alg_color kWidgetTextColor{34, 38, 43, 255};

// 分组框只绘制边框和标题，内部沿用对话框底色。
void fd_dress_group(alg_widget group) {
    if (group == 0) return;
    alg_widget_set_style_color(group, ALG_STYLE_BACKGROUND, kFaceColor, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_color(group, ALG_STYLE_TEXT_COLOR, kGroupTitleColor, ALG_STYLE_ANY_STATE);
}

// 数据填充

/// 第 index 条字体族（列表第 index 行 = ABI 第 index 条）。返回 false = 拿不到。
bool fd_family_at(alg_widget self, int32_t index, alg_font_family* out) {
    if (index < 0) return false;
    alg_engine engine = alg_widget_engine(self);
    if (engine == 0) return false;
    return alg_engine_font_family_at(engine, index, out) == 1;
}

int32_t fd_find_family(alg_widget self, const char* name, int32_t count) {
    if (name == nullptr || name[0] == '\0') return -1;
    for (int32_t i = 0; i < count; ++i) {
        alg_font_family f{};
        if (!fd_family_at(self, i, &f)) continue;
        if (fd_name_eq(f.name_utf8, name)) return i;
    }
    return -1;
}

// 切换字体族后重建字形列表。
void fd_fill_styles(alg_widget self, FontDialogState& s) {
    algui_list_view_clear_rows(s.list_style);
    s.style_count = 0;
    if (s.list_family == 0 || s.list_style == 0) return;

    const int32_t fi = algui_list_view_selected(s.list_family);
    alg_font_family fam{};
    const uint32_t faces = (fi >= 0 && fd_family_at(self, fi, &fam)) ? fam.faces : 0u;

    FdStyle styles[4];
    const int n = fd_build_styles(s.desc.flags, faces, styles, 4);
    for (int i = 0; i < n; ++i) {
        const char* cells[1] = {styles[i].name};
        algui_list_view_add_row(s.list_style, cells, 1);
    }
    s.style_count = n;

    // 根据当前字重和斜体选项恢复选中项。
    int pick = 0;
    for (int i = 0; i < n; ++i) {
        if (styles[i].weight == s.desc.weight && styles[i].italic == s.desc.italic) { pick = i; break; }
    }
    s.suppress = 1;
    algui_list_view_set_selected(s.list_style, pick);
    s.suppress = 0;
}

void fd_update_status(alg_widget self, FontDialogState& s) {
    if (s.status == 0) return;
    const char* msg = "";

    const int32_t si = algui_list_view_selected(s.list_style);
    if (si >= 0) {
        const int32_t fi = algui_list_view_selected(s.list_family);
        alg_font_family fam{};
        const uint32_t faces = (fi >= 0 && fd_family_at(self, fi, &fam)) ? fam.faces : 0u;
        FdStyle styles[4];
        const int n = fd_build_styles(s.desc.flags, faces, styles, 4);
        if (si < n && styles[si].simulated) msg = kStr.synth;
    }

    if (msg[0] == '\0') {
        const int32_t fi = algui_list_view_selected(s.list_family);
        alg_font_family fam{};
        if (fi >= 0 && fd_family_at(self, fi, &fam)) {
            const uint32_t t = fam.type;
            if (t & ALG_FONT_TYPE_TT_OPENTYPE)       msg = kStr.tt_opentype;
            else if (t & ALG_FONT_TYPE_PS_OPENTYPE)  msg = kStr.ps_opentype;
            else if (t & ALG_FONT_TYPE_TYPE1)        msg = kStr.type1;
            else if (t & ALG_FONT_TYPE_TRUETYPE)     msg = kStr.truetype;
            else if (t & ALG_FONT_TYPE_RASTER)       msg = kStr.gdi_font;
            // 未提供字体类型时将状态行留空。
        }
    }
    alg_widget_set_text(s.status, msg);
}

// 使用尚未提交的选择更新预览。
void fd_update_sample(FontDialogState& s) {
    if (s.sample == 0) return;
    alg_widget_set_text(s.sample, fd_sample_text(s.desc.charset));
    alg_widget_set_font_family(s.sample, s.desc.family_utf8[0] != '\0' ? s.desc.family_utf8
                                                                      : kDlgFontFamily);
    const int32_t tenth = s.desc.point_size10 > 0 ? s.desc.point_size10 : kDefPointSize * 10;
    alg_widget_set_font_size(s.sample, static_cast<float>(tenth) * 96.0f / 720.0f);
    alg_widget_set_font_weight(s.sample, s.desc.weight > 0 ? s.desc.weight : 400);
    alg_widget_set_font_italic(s.sample, s.desc.italic != 0 ? 1 : 0);
}

// 从各控件读取当前选择。
void fd_desc_from_ui(alg_widget self, FontDialogState& s, alg_font_desc* out) {
    *out = s.desc;                                    // 以当前值为初值

    const int32_t fi = algui_list_view_selected(s.list_family);
    alg_font_family fam{};
    if (fi >= 0 && fd_family_at(self, fi, &fam)) {
        fd_copy(out->family_utf8, sizeof(out->family_utf8), fam.name_utf8);
        out->flags &= ~static_cast<uint32_t>(ALG_FONT_NO_FACE_SEL);
    } else {
        out->flags |= ALG_FONT_NO_FACE_SEL;
    }

    const int32_t si = algui_list_view_selected(s.list_style);
    FdStyle styles[4];
    const int nstyle = fd_build_styles(s.desc.flags, fi >= 0 ? fam.faces : 0u, styles, 4);
    if (si >= 0 && si < nstyle) {
        out->weight = styles[si].weight;
        out->italic = styles[si].italic;
        out->flags &= ~static_cast<uint32_t>(ALG_FONT_NO_STYLE_SEL);
    } else {
        out->flags |= ALG_FONT_NO_STYLE_SEL;
    }

    const int32_t zi = algui_list_view_selected(s.list_size);
    FdSize sizes[kZihaoCount + kFixedCount];
    const int nsize = fd_build_sizes(out->flags, out->size_min, out->size_max, sizes,
                                     kZihaoCount + kFixedCount);
    if (zi >= 0 && zi < nsize) {
        out->point_size10 = sizes[zi].tenth;
        out->flags &= ~static_cast<uint32_t>(ALG_FONT_NO_SIZE_SEL);
    } else {
        out->point_size10 = kDefPointSize * 10;
        out->flags |= ALG_FONT_NO_SIZE_SEL;
    }

    out->strikeout = s.check_strike != 0 ? algui_check_box_is_checked(s.check_strike) : 0;
    out->underline = s.check_underline != 0 ? algui_check_box_is_checked(s.check_underline) : 0;
    out->charset = s.desc.charset;

    if ((out->flags & ALG_FONT_EFFECTS) != 0 && s.combo_color != 0) {
        const int32_t ci = algui_combo_box_selected(s.combo_color);
        if (ci >= 0 && ci < kColorCount) out->color = kColors[ci];
    }
}

// 事件回调（都是 C 函数指针 + void* user，user 一律是对话框自己）
void fd_refresh(alg_widget self, FontDialogState& s) {
    fd_update_sample(s);
    fd_update_status(self, s);
    alg_widget_invalidate(self);
}

void ALG_CALL fd_on_family(alg_widget /*list*/, int32_t index, void* user) {
    auto self = alg_widget_from_user(user);
    FontDialogState* s = fd_of(self);
    if (s == nullptr || s->suppress != 0) return;
    if (index < 0) return;
    alg_font_family fam{};
    if (!fd_family_at(self, index, &fam)) return;
    fd_copy(s->desc.family_utf8, sizeof(s->desc.family_utf8), fam.name_utf8);
    // 切换字体族后重建字形与字号列表。
    const int32_t keep_size = algui_list_view_selected(s->list_size);
    fd_fill_styles(self, *s);
    if (keep_size >= 0 && keep_size < s->size_count) {
        s->suppress = 1;
        algui_list_view_set_selected(s->list_size, keep_size);
        s->suppress = 0;
    }
    fd_refresh(self, *s);
}

void ALG_CALL fd_on_style(alg_widget /*list*/, int32_t index, void* user) {
    auto self = alg_widget_from_user(user);
    FontDialogState* s = fd_of(self);
    if (s == nullptr || s->suppress != 0) return;
    const int32_t fi = algui_list_view_selected(s->list_family);
    alg_font_family fam{};
    const uint32_t faces = (fi >= 0 && fd_family_at(self, fi, &fam)) ? fam.faces : 0u;
    FdStyle styles[4];
    const int n = fd_build_styles(s->desc.flags, faces, styles, 4);
    if (index >= 0 && index < n) {
        // 将当前字形选择写入工作副本。
        s->desc.weight = styles[index].weight;
        s->desc.italic = styles[index].italic;
    }
    fd_refresh(self, *s);
}

void ALG_CALL fd_on_size(alg_widget /*list*/, int32_t index, void* user) {
    auto self = alg_widget_from_user(user);
    FontDialogState* s = fd_of(self);
    if (s == nullptr || s->suppress != 0) return;
    FdSize sizes[kZihaoCount + kFixedCount];
    const int n = fd_build_sizes(s->desc.flags, s->desc.size_min, s->desc.size_max, sizes,
                                 kZihaoCount + kFixedCount);
    if (index >= 0 && index < n) s->desc.point_size10 = sizes[index].tenth;
    fd_refresh(self, *s);
}

void ALG_CALL fd_on_color(alg_widget /*combo*/, int32_t id, void* user) {
    auto self = alg_widget_from_user(user);
    FontDialogState* s = fd_of(self);
    if (s == nullptr || s->suppress != 0) return;
    if (id >= 0 && id < kColorCount) s->desc.color = kColors[id];
    fd_refresh(self, *s);
}

void ALG_CALL fd_on_check(alg_widget /*btn*/, void* user) {
    auto self = alg_widget_from_user(user);
    FontDialogState* s = fd_of(self);
    if (s == nullptr) return;
    if (s->check_strike != 0) s->desc.strikeout = algui_check_box_is_checked(s->check_strike);
    if (s->check_underline != 0) s->desc.underline = algui_check_box_is_checked(s->check_underline);
    fd_refresh(self, *s);
}

void fd_close_with(alg_widget self, int32_t event) {
    FontDialogState* s = fd_of(self);
    if (s == nullptr) return;
    alg_font_desc result{};
    result.struct_size = sizeof(result);
    if (event != ALGUI_FONT_DIALOG_CANCEL) {
        fd_desc_from_ui(self, *s, &result);
        s->desc = result;
    }
    if (s->got_result == 0 && s->on_result != nullptr) {
        s->on_result(self, event, event != ALGUI_FONT_DIALOG_CANCEL ? &result : nullptr, s->user);
    }
    if (event != ALGUI_FONT_DIALOG_APPLY) {
        // “应用”会通知调用方并保留对话框。
        s->got_result = 1;
        alg_widget top = algui_popup_top();
        if (top != 0) algui_popup_close(top);
    }
}

void ALG_CALL fd_on_ok(alg_widget /*btn*/, void* user) {
    fd_close_with(alg_widget_from_user(user), ALGUI_FONT_DIALOG_OK);
}
void ALG_CALL fd_on_cancel(alg_widget /*btn*/, void* user) {
    fd_close_with(alg_widget_from_user(user), ALGUI_FONT_DIALOG_CANCEL);
}
void ALG_CALL fd_on_apply(alg_widget /*btn*/, void* user) {
    fd_close_with(alg_widget_from_user(user), ALGUI_FONT_DIALOG_APPLY);
}
void ALG_CALL fd_on_help(alg_widget /*btn*/, void* /*user*/) {
}

void fd_layout(alg_widget self, FontDialogState& s) {
    const alg_rect body = alg_widget_get_bounds(self);
    const float ox = body.x;
    const float oy = body.y;
    auto put = [&](alg_widget w, int x, int y, int dw, int dh, float h_override) {
        if (w == 0) return;
        alg_rect r{xdu(x), ydu(y), xdu(dw), h_override > 0.0f ? h_override : ydu(dh)};
        r.x += ox;
        r.y += oy;
        alg_widget_set_bounds(w, &r);
    };

    const float combo_h = static_cast<float>(kComboClosedH);
    put(s.label_font, kX_Stc1, kY_Stc1, kStc1W, kStc1H, 0.0f);
    put(s.label_style, kX_Stc2, kY_Stc2, kStc2W, kStc2H, 0.0f);
    put(s.label_size, kX_Stc3, kY_Stc3, kStc3W, kStc3H, 0.0f);
    put(s.group_effects, kX_Grp1, kY_Grp1, kGrp1W, kGrp1H, 0.0f);
    put(s.check_strike, kX_Chx1, kY_Chx1, kChx1W, kChx1H, 0.0f);
    put(s.check_underline, kX_Chx2, kY_Chx2, kChx2W, kChx2H, 0.0f);
    put(s.label_color, kX_Stc4, kY_Stc4, kStc4W, kStc4H, 0.0f);
    put(s.group_sample, kX_Grp2, kY_Grp2, kGrp2W, kGrp2H, 0.0f);
    put(s.label_script, kX_Stc7, kY_Stc7, kStc7W, kStc7H, 0.0f);
    put(s.list_family, kX_Cmb1, kY_Cmb1, kCmb1W, kCmb1H, 0.0f);
    put(s.list_style, kX_Cmb2, kY_Cmb2, kCmb2W, kCmb2H, 0.0f);
    put(s.list_size, kX_Cmb3, kY_Cmb3, kCmb3W, kCmb3H, 0.0f);
    put(s.combo_color, kX_Cmb4, kY_Cmb4, kCmb4W, 0, combo_h);
    put(s.combo_script, kX_Cmb5, kY_Cmb5, kCmb5W, 0, combo_h);
    put(s.sample, kX_Stc5, kY_Stc5, kStc5W, kStc5H, 0.0f);
    put(s.status, kX_Stc6, kY_Stc6, kStc6W, kStc6H, 0.0f);
    put(s.btn_ok, kX_Btn, kY_Ok, kBtnW, kBtnH, 0.0f);
    put(s.btn_cancel, kX_Btn, kY_Cancel, kBtnW, kBtnH, 0.0f);
    put(s.btn_apply, kX_Btn, kY_Apply, kBtnW, kBtnH, 0.0f);
    put(s.btn_help, kX_Btn, kY_Help, kBtnW, kBtnH, 0.0f);

    s.laid_x = body.x;
    s.laid_y = body.y;
    s.laid_w = body.w;
    s.laid_h = body.h;
}

bool fd_color_eq(alg_color a, alg_color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

alg_color fd_mix(alg_color a, alg_color b, float t) {
    auto ch = [t](uint8_t x, uint8_t y) -> uint8_t {
        const float v = static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t;
        return static_cast<uint8_t>(v < 0.0f ? 0.0f : (v > 255.0f ? 255.0f : v + 0.5f));
    };
    return {ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), ch(a.a, b.a)};
}

// 当调用方覆盖了背景/文字/强调色/表面色时，把现代主题同步到所有内置子控件；
// 未指定背景时使用浅灰色。
void fd_sync_theme(alg_widget self, FontDialogState& s) {
    const alg_color none{0, 0, 0, 0};
    const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kFaceColor, ALG_STYLE_ANY_STATE);
    const alg_color raw_text = alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR, none, ALG_STYLE_ANY_STATE);
    const alg_color raw_border = alg_widget_style_color(self, ALG_STYLE_BORDER_COLOR, none, ALG_STYLE_ANY_STATE);
    const alg_color raw_accent = alg_widget_style_color(self, ALGUI_STYLE_FD_ACCENT, none, ALG_STYLE_ANY_STATE);
    const alg_color raw_surface = alg_widget_style_color(self, ALGUI_STYLE_FD_SURFACE, none, ALG_STYLE_ANY_STATE);
    const alg_color raw_btn = alg_widget_style_color(self, ALGUI_STYLE_FD_BUTTON_BG, none, ALG_STYLE_ANY_STATE);

    const bool custom = !fd_color_eq(bg, kFaceColor) || raw_text.a != 0 || raw_border.a != 0 ||
                        raw_accent.a != 0 || raw_surface.a != 0 || raw_btn.a != 0;
    if (!custom && !s.themed) return;
    if (s.themed && fd_color_eq(bg, s.th_bg) && fd_color_eq(raw_text, s.th_text) &&
        fd_color_eq(raw_border, s.th_border) && fd_color_eq(raw_accent, s.th_accent) &&
        fd_color_eq(raw_surface, s.th_surface) && fd_color_eq(raw_btn, s.th_btn_bg)) {
        return;
    }
    s.themed = 1;
    s.th_bg = bg;
    s.th_text = raw_text;
    s.th_border = raw_border;
    s.th_accent = raw_accent;
    s.th_surface = raw_surface;
    s.th_btn_bg = raw_btn;

    const bool dark = algui::extras::is_dark_surface(bg);
    const alg_color text = raw_text.a ? raw_text
        : (dark ? alg_color{234, 236, 248, 255} : alg_color{30, 32, 46, 255});
    const alg_color muted = fd_mix(text, bg, 0.35f);
    const alg_color border = raw_border.a ? raw_border
        : (dark ? alg_color{66, 68, 86, 255} : alg_color{204, 206, 224, 255});
    const alg_color accent = raw_accent.a ? raw_accent : alg_color{113, 96, 232, 255};
    const alg_color surface = raw_surface.a ? raw_surface
        : (dark ? alg_color{26, 26, 36, 255} : alg_color{255, 255, 255, 255});
    const alg_color btn_bg = raw_btn.a ? raw_btn
        : (dark ? alg_color{42, 42, 56, 255} : alg_color{236, 237, 246, 255});
    const alg_color btn_hover = dark ? fd_mix(btn_bg, {255, 255, 255, 255}, 0.10f)
                                     : fd_mix(btn_bg, {0, 0, 0, 255}, 0.06f);
    const alg_color btn_press = dark ? fd_mix(btn_bg, {0, 0, 0, 255}, 0.14f)
                                     : fd_mix(btn_bg, {0, 0, 0, 255}, 0.12f);
    const alg_color hover_row = dark ? alg_color{46, 46, 64, 255} : alg_color{236, 236, 248, 255};
    const alg_color sel_row = dark ? accent : fd_mix(surface, accent, 0.24f);
    const alg_color hairline = dark ? alg_color{42, 44, 58, 255} : alg_color{232, 233, 242, 255};

    alg_widget labels[] = {s.label_font, s.label_style, s.label_size, s.label_color, s.label_script, s.sample};
    for (alg_widget lb : labels) {
        if (lb != 0) alg_widget_set_style_color_all(lb, ALG_STYLE_TEXT_COLOR, text);
    }
    if (s.status != 0) alg_widget_set_style_color_all(s.status, ALG_STYLE_TEXT_COLOR, muted);

    alg_widget groups[] = {s.group_effects, s.group_sample};
    for (alg_widget grp : groups) {
        if (grp == 0) continue;
        alg_widget_set_style_color_all(grp, ALG_STYLE_BACKGROUND, bg);
        alg_widget_set_style_color_all(grp, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_style_color_all(grp, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_number(grp, ALG_STYLE_BORDER_RADIUS, 6.0f, ALG_STYLE_ANY_STATE);
    }

    alg_widget lists[] = {s.list_family, s.list_style, s.list_size};
    for (alg_widget lv : lists) {
        if (lv == 0) continue;
        alg_widget_set_style_color_all(lv, ALG_STYLE_BACKGROUND, surface);
        alg_widget_set_style_color_all(lv, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_color_all(lv, ALGUI_STYLE_LIST_TEXT_COLOR, text);
        alg_widget_set_style_color_all(lv, ALGUI_STYLE_LIST_LINE_COLOR, hairline);
        alg_widget_set_style_color_all(lv, ALGUI_STYLE_LIST_HOVER_COLOR, hover_row);
        alg_widget_set_style_color_all(lv, ALGUI_STYLE_LIST_SELECT_COLOR, sel_row);
        alg_widget_set_style_number(lv, ALG_STYLE_BORDER_RADIUS, 5.0f, ALG_STYLE_ANY_STATE);
    }

    alg_widget checks[] = {s.check_strike, s.check_underline};
    for (alg_widget ck : checks) {
        if (ck == 0) continue;
        alg_widget_set_style_color_all(ck, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_style_color(ck, ALG_STYLE_TEXT_COLOR, muted, ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(ck, ALG_STYLE_BACKGROUND, surface);
        alg_widget_set_style_color(ck, ALG_STYLE_BACKGROUND, hover_row, ALG_STATE_HOVER);
        alg_widget_set_style_color(ck, ALG_STYLE_BACKGROUND, accent, ALG_STATE_CHECKED);
        alg_widget_set_style_color_all(ck, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_color(ck, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_HOVER);
        alg_widget_set_style_color(ck, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_FOCUSED);
        alg_widget_set_style_color(ck, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_PRESSED);
        alg_widget_set_style_color(ck, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_CHECKED);
        alg_widget_set_style_color_all(ck, ALGUI_STYLE_CHECK_COLOR, {255, 255, 255, 255});
    }

    alg_widget combos[] = {s.combo_color, s.combo_script};
    for (alg_widget cb : combos) {
        if (cb == 0) continue;
        alg_widget_set_style_number(cb, ALG_STYLE_BORDER_RADIUS, 5.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color_all(cb, ALG_STYLE_BACKGROUND, surface);
        alg_widget_set_style_color(cb, ALG_STYLE_BACKGROUND, hover_row, ALG_STATE_HOVER);
        alg_widget_set_style_color(cb, ALG_STYLE_BACKGROUND, fd_mix(surface, bg, 0.45f), ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(cb, ALG_STYLE_BORDER_COLOR, border);
        alg_widget_set_style_color(cb, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_HOVER);
        alg_widget_set_style_color(cb, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_FOCUSED);
        alg_widget_set_style_color(cb, ALG_STYLE_BORDER_COLOR, hairline, ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(cb, ALG_STYLE_TEXT_COLOR, text);
        alg_widget_set_style_color(cb, ALG_STYLE_TEXT_COLOR, muted, ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(cb, ALGUI_STYLE_COMBO_TEXT, text);
        alg_widget_set_style_color(cb, ALGUI_STYLE_COMBO_TEXT, muted, ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(cb, ALGUI_STYLE_COMBO_ARROW, muted);
        alg_widget_set_style_color_all(cb, ALGUI_STYLE_COMBO_POPUP_BG, surface);
        alg_widget_set_style_color_all(cb, ALGUI_STYLE_COMBO_POPUP_BORDER, border);
        alg_widget_set_style_color_all(cb, ALGUI_STYLE_COMBO_HOVER_BG, hover_row);
        alg_widget_set_style_color_all(cb, ALGUI_STYLE_COMBO_SELECT_BG, sel_row);
    }

    auto dress_btn = [&](alg_widget b, alg_color n, alg_color h, alg_color p, alg_color bdr, alg_color fg) {
        if (b == 0) return;
        alg_widget_set_style_number(b, ALG_STYLE_BORDER_RADIUS, 5.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(b, ALG_STYLE_BORDER_WIDTH, 1.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color_all(b, ALG_STYLE_BACKGROUND, n);
        alg_widget_set_style_color(b, ALG_STYLE_BACKGROUND, h, ALG_STATE_HOVER);
        alg_widget_set_style_color(b, ALG_STYLE_BACKGROUND, p, ALG_STATE_PRESSED);
        alg_widget_set_style_color(b, ALG_STYLE_BACKGROUND, fd_mix(bg, btn_bg, 0.45f), ALG_STATE_DISABLED);
        alg_widget_set_style_color_all(b, ALG_STYLE_BORDER_COLOR, bdr);
        alg_widget_set_style_color(b, ALG_STYLE_BORDER_COLOR, accent, ALG_STATE_FOCUSED);
        alg_widget_set_style_color_all(b, ALG_STYLE_TEXT_COLOR, fg);
        alg_widget_set_style_color(b, ALG_STYLE_TEXT_COLOR, muted, ALG_STATE_DISABLED);
    };
    const alg_color acc_hover = fd_mix(accent, {255, 255, 255, 255}, 0.12f);
    const alg_color acc_press = fd_mix(accent, {0, 0, 0, 255}, 0.14f);
    dress_btn(s.btn_ok, accent, acc_hover, acc_press, accent, {255, 255, 255, 255});
    dress_btn(s.btn_cancel, btn_bg, btn_hover, btn_press, border, text);
    dress_btn(s.btn_apply, btn_bg, btn_hover, btn_press, border, text);
    dress_btn(s.btn_help, btn_bg, btn_hover, btn_press, border, text);
}

int32_t ALG_CALL fd_proc(alg_widget self, int32_t event, const alg_widget_event_info* info,
                         void* /*user*/) {
    auto* s = static_cast<FontDialogState*>(alg_widget_user_data(self));
    if (s == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT: {
            std::memset(s, 0, sizeof(*s));
            s->magic = kFdMagic;
            s->desc.struct_size = sizeof(alg_font_desc);
            s->desc.flags = ALG_FONT_CHINESE_SIZE;
            s->desc.weight = 400;
            s->desc.point_size10 = kDefPointSize * 10;
            s->desc.color = kColors[0];
            s->laid_x = s->laid_y = s->laid_w = s->laid_h = -1.0f;
            return 1;
        }
        case ALG_WE_PAINT: {
            // 尺寸/位置变了要重摆（调用方可能不调 resize_to_content 而直接 set_bounds）
            const alg_rect body = alg_widget_get_bounds(self);
            if (body.x != s->laid_x || body.y != s->laid_y || body.w != s->laid_w ||
                body.h != s->laid_h) {
                fd_layout(self, *s);
            }
            fd_sync_theme(self, *s);
            // 自行填充对话框背景。
            if (info != nullptr && info->canvas != nullptr) {
                // 将局部矩形平移到窗口坐标后再绘制。
                const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kFaceColor,
                                                            ALG_STYLE_ANY_STATE);
                if (bg.a != 0) {
                    if (s->themed) alg_canvas_fill_round_rect(info->canvas, &body, 6.0f, bg);
                    else alg_canvas_fill_rect(info->canvas, &body, bg);
                }
            }
            return 0;
        }
        case ALG_WE_DESTROY:
            s->magic = 0;
            return 0;
        default:
            return 0;
    }
}

}  // namespace

// 字体对话框的公共 ABI

alg_widget ALG_CALL algui_font_dialog_create(alg_widget parent, const alg_font_desc* initial,
                                              algui_font_dialog_fn on_result, void* user) {
    if (!parent || (initial && algui::abi::declared_size(initial) < sizeof(*initial))) return 0;
    // ① 必须建在弹层内容容器上（与消息框同一条纪律：宁可失败也不要装错地方）
    if (algui_popup_top() != parent) return 0;
    // 拒绝上限小于下限的字号范围。
    if (initial != nullptr && (initial->flags & ALG_FONT_LIMIT_SIZE) != 0 &&
        initial->size_max < initial->size_min) {
        return 0;
    }
    // 不存在可用字体时返回错误。
    alg_engine engine = alg_widget_engine(parent);
    if (engine == 0) return 0;
    const int32_t family_count = alg_engine_font_family_count(engine);
    if (family_count <= 0) return 0;

    const alg_rect r{0.0f, 0.0f, static_cast<float>(kClientW), static_cast<float>(kClientH)};
    alg_widget w = alg_widget_create_ex(parent, ALGUI_CLASS_FONT_DIALOG, &r);
    if (w == 0) return 0;
    FontDialogState* s = fd_of(w);
    if (s == 0) return 0;

    uint32_t flags = ALG_FONT_CHINESE_SIZE;
    if (initial != nullptr) {
        s->desc = *initial;
        s->desc.family_utf8[sizeof(s->desc.family_utf8) - 1] = '\0';
        flags = initial->flags;
    }
    flags &= ~(ALG_FONT_NO_FACE_SEL | ALG_FONT_NO_STYLE_SEL | ALG_FONT_NO_SIZE_SEL);
    s->desc.struct_size = sizeof(alg_font_desc);
    s->desc.flags = flags;
    if (s->desc.weight == 0) s->desc.weight = 400;
    if (s->desc.point_size10 <= 0) s->desc.point_size10 = kDefPointSize * 10;
    s->on_result = on_result;
    s->user = user;
    s->family_count = family_count;

    // 先创建分组框，使其位于其他控件下方。
    fd_apply_font(w);
    alg_widget_set_style_color(w, ALG_STYLE_BACKGROUND, kFaceColor, ALG_STYLE_ANY_STATE);

    auto label = [&](int dw, int dh, const char* text) {
        const alg_rect lr{0.0f, 0.0f, xdu(dw), ydu(dh)};
        alg_widget l = alg_label_create(w, &lr, text);
        fd_apply_font(l);
        return l;
    };
    alg_widget stc1 = label(kStc1W, kStc1H, kStr.font);
    alg_widget stc2 = label(kStc2W, kStc2H, kStr.style);
    alg_widget stc3 = label(kStc3W, kStc3H, kStr.size);
    s->label_font = stc1;
    s->label_style = stc2;
    s->label_size = stc3;

    auto make_list = [&](int dw, int dh) {
        const alg_rect lr{0.0f, 0.0f, xdu(dw), ydu(dh)};
        alg_widget l = alg_widget_create_ex(w, ALGUI_CLASS_LIST_VIEW, &lr);
        if (l == 0) return l;
        const float widths[1] = {0.0f};       // <= 0 = 弹性，占满视口
        const char* titles[1] = {""};
        algui_list_view_set_columns(l, widths, titles, 1);
        algui_list_view_set_selection_mode(l, ALG_LIST_SEL_SINGLE);
        alg_widget_set_style_number(l, ALGUI_STYLE_LIST_ROW_HEIGHT, kRowH, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(l, ALGUI_STYLE_LIST_HEADER_HEIGHT, 0.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(l, ALGUI_STYLE_LIST_CELL_PAD, 4.0f, ALG_STYLE_ANY_STATE);
        fd_apply_font(l);
        return l;
    };
    s->list_family = make_list(kCmb1W, kCmb1H);
    s->list_style = make_list(kCmb2W, kCmb2H);
    s->list_size = make_list(kCmb3W, kCmb3H);
    if (s->list_family == 0 || s->list_style == 0 || s->list_size == 0) {
        alg_widget_destroy(w);
        return 0;
    }
    algui_list_view_on_select(s->list_family, &fd_on_family, alg_widget_to_user(w));
    algui_list_view_on_select(s->list_style, &fd_on_style, alg_widget_to_user(w));
    algui_list_view_on_select(s->list_size, &fd_on_size, alg_widget_to_user(w));

    // 效果组（grp1）+ 两个复选框（chx1 = 删除线、chx2 = 下划线）
    const alg_rect gr{0.0f, 0.0f, xdu(kGrp1W), ydu(kGrp1H)};
    alg_widget grp1 = alg_widget_create_ex(w, ALGUI_CLASS_GROUP_BOX, &gr);
    if (grp1 != 0) { alg_widget_set_text(grp1, kStr.effects); fd_apply_font(grp1); fd_dress_group(grp1); }
    s->group_effects = grp1;

    const alg_rect cr1{0.0f, 0.0f, xdu(kChx1W), ydu(kChx1H)};
    s->check_strike = alg_widget_create_ex(w, ALGUI_CLASS_CHECK_BOX, &cr1);
    if (s->check_strike != 0) {
        alg_widget_set_text(s->check_strike, kStr.strikeout);
        fd_apply_font(s->check_strike);
        alg_widget_set_style_color(s->check_strike, ALG_STYLE_TEXT_COLOR, kWidgetTextColor,
                                   ALG_STYLE_ANY_STATE);
        alg_widget_on_click(s->check_strike, &fd_on_check, alg_widget_to_user(w));
    }
    const alg_rect cr2{0.0f, 0.0f, xdu(kChx2W), ydu(kChx2H)};
    s->check_underline = alg_widget_create_ex(w, ALGUI_CLASS_CHECK_BOX, &cr2);
    if (s->check_underline != 0) {
        alg_widget_set_text(s->check_underline, kStr.underline);
        fd_apply_font(s->check_underline);
        alg_widget_set_style_color(s->check_underline, ALG_STYLE_TEXT_COLOR, kWidgetTextColor,
                                   ALG_STYLE_ANY_STATE);
        alg_widget_on_click(s->check_underline, &fd_on_check, alg_widget_to_user(w));
    }

    alg_widget stc4 = label(kStc4W, kStc4H, kStr.color);
    s->label_color = stc4;

    // 颜色下拉框包含 16 种纯色。
    auto make_dropdown = [&](int dw) {
        const alg_rect lr{0.0f, 0.0f, xdu(dw), static_cast<float>(kComboClosedH)};
        alg_widget c = alg_widget_create_ex(w, ALGUI_CLASS_COMBO_BOX, &lr);
        if (c != 0) fd_apply_font(c);
        return c;
    };
    s->combo_color = make_dropdown(kCmb4W);
    if (s->combo_color != 0) {
        for (int i = 0; i < kColorCount; ++i) algui_combo_box_add_item(s->combo_color, kColorNames[i]);
        alg_widget_set_style_number(s->combo_color, ALGUI_STYLE_COMBO_ROW_H, kRowH,
                                    ALG_STYLE_ANY_STATE);
        algui_combo_box_on_change(s->combo_color, &fd_on_color, alg_widget_to_user(w));
    }

    // 示例组（grp2）+ 示例框（stc5）
    const alg_rect sr{0.0f, 0.0f, xdu(kGrp2W), ydu(kGrp2H)};
    alg_widget grp2 = alg_widget_create_ex(w, ALGUI_CLASS_GROUP_BOX, &sr);
    if (grp2 != 0) { alg_widget_set_text(grp2, kStr.sample); fd_apply_font(grp2); fd_dress_group(grp2); }
    s->group_sample = grp2;

    {
        const alg_rect lr{0.0f, 0.0f, xdu(kStc5W), ydu(kStc5H)};
        s->sample = alg_label_create(w, &lr, "AaBbYyZz");
        if (s->sample != 0) {
            alg_widget_set_text_align(s->sample, ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE);
            fd_apply_font(s->sample);
        }
    }

    s->status = label(kStc6W, kStc6H, "");

    {
        alg_widget stc7 = label(kStc7W, kStc7H, kStr.script);
        s->label_script = stc7;
        s->combo_script = make_dropdown(kCmb5W);
        if (s->combo_script != 0) {
            algui_combo_box_add_item(s->combo_script, kStr.no_script);
            algui_combo_box_set_selected(s->combo_script, 0);
            alg_widget_set_enabled(s->combo_script, 0);
        }
    }

    // 四个按钮（IDOK / IDCANCEL / psh3 / pshHelp）
    auto button = [&](const char* text, alg_click_fn fn) {
        const alg_rect br{0.0f, 0.0f, xdu(kBtnW), ydu(kBtnH)};
        alg_widget b = alg_button_create(w, &br, text);
        if (b != 0) {
            fd_apply_font(b);
            alg_widget_on_click(b, fn, alg_widget_to_user(w));
        }
        return b;
    };
    s->btn_ok = button(kStr.ok, &fd_on_ok);
    s->btn_cancel = button(kStr.cancel, &fd_on_cancel);
    s->btn_apply = button(kStr.apply, &fd_on_apply);
    s->btn_help = button(kStr.help, &fd_on_help);

    if ((flags & ALG_FONT_APPLY) == 0 && s->btn_apply != 0) {
        alg_widget_set_visible(s->btn_apply, 0);
    }
    if ((flags & ALG_FONT_SHOWHELP) == 0 && s->btn_help != 0) {
        alg_widget_set_visible(s->btn_help, 0);
    }
    if ((flags & ALG_FONT_EFFECTS) == 0) {
        if (stc4 != 0) alg_widget_set_visible(stc4, 0);
        if (s->combo_color != 0) alg_widget_set_visible(s->combo_color, 0);
        if (grp1 != 0) alg_widget_set_visible(grp1, 0);
        if (s->check_strike != 0) alg_widget_set_visible(s->check_strike, 0);
        if (s->check_underline != 0) alg_widget_set_visible(s->check_underline, 0);
    } else {
        // 按初始字体同步效果选项。
        if (s->check_strike != 0) algui_check_box_set_checked(s->check_strike, s->desc.strikeout);
        if (s->check_underline != 0) algui_check_box_set_checked(s->check_underline, s->desc.underline);
        // 按初始颜色选中色表项。
        int32_t pick = 0;
        for (int32_t i = kColorCount - 1; i > 0; --i) {
            if (kColors[i].r == s->desc.color.r && kColors[i].g == s->desc.color.g &&
                kColors[i].b == s->desc.color.b) {
                pick = i;
                break;
            }
        }
        if (s->combo_color != 0) {
            s->suppress = 1;
            algui_combo_box_set_selected(s->combo_color, pick);
            s->suppress = 0;
        }
        s->desc.color = kColors[pick];
    }

    for (int32_t i = 0; i < family_count; ++i) {
        alg_font_family f{};
        if (!fd_family_at(w, i, &f)) continue;
        const char* cells[1] = {f.name_utf8};
        algui_list_view_add_row(s->list_family, cells, 1);
    }
    int32_t fam_sel = fd_find_family(w, s->desc.family_utf8, family_count);
    if (fam_sel < 0) fam_sel = 0;
    {
        alg_font_family f{};
        if (fd_family_at(w, fam_sel, &f)) {
            fd_copy(s->desc.family_utf8, sizeof(s->desc.family_utf8), f.name_utf8);
        }
    }
    s->suppress = 1;
    algui_list_view_set_selected(s->list_family, fam_sel);
    algui_list_view_scroll_to_row(s->list_family, fam_sel);
    s->suppress = 0;

    // 字号列表（建时定死；DWrite 的集合里没有位图字体，所以换族不用重填）
    {
        FdSize sizes[kZihaoCount + kFixedCount];
        const int n = fd_build_sizes(flags, s->desc.size_min, s->desc.size_max, sizes,
                                     kZihaoCount + kFixedCount);
        for (int i = 0; i < n; ++i) {
            const char* cells[1] = {sizes[i].name};
            algui_list_view_add_row(s->list_size, cells, 1);
        }
        s->size_count = n;
        int pick = -1;
        for (int i = 0; i < n; ++i) {
            if (sizes[i].tenth == s->desc.point_size10) { pick = i; break; }
        }
        s->suppress = 1;
        algui_list_view_set_selected(s->list_size, pick);
        if (pick >= 0) algui_list_view_scroll_to_row(s->list_size, pick);
        s->suppress = 0;
    }

    // 字形列表（依赖上面选中的族）
    fd_fill_styles(w, *s);

    fd_update_sample(*s);
    fd_update_status(w, *s);
    fd_layout(w, *s);
    return w;
}

int32_t ALG_CALL algui_font_dialog_result(alg_widget dialog, alg_font_desc* out_result) {
    FontDialogState* s = fd_of(dialog);
    if (s == nullptr || !algui::abi::output_fits(out_result)) return 0;
    const uint32_t keep = out_result->struct_size;
    fd_desc_from_ui(dialog, *s, out_result);
    if (keep != 0) out_result->struct_size = keep;
    return 1;
}

void ALG_CALL algui_font_dialog_close(alg_widget dialog, int32_t event) {
    if (fd_of(dialog) == nullptr) return;
    fd_close_with(dialog, event);
}

int32_t ALG_CALL algui_font_dialog_resize_to_content(alg_widget dialog) {
    FontDialogState* s = fd_of(dialog);
    if (s == nullptr) return 0;
    // 子控件位置使用窗口坐标。
    float px = 0.0f, py = 0.0f;
    if (alg_widget parent = alg_widget_parent(dialog)) {
        const alg_rect pb = alg_widget_get_bounds(parent);
        px = pb.x;
        py = pb.y;
    }
    const alg_rect want{px, py, static_cast<float>(kClientW), static_cast<float>(kClientH)};
    alg_widget_set_bounds(dialog, &want);
    fd_layout(dialog, *s);
    alg_widget_invalidate(dialog);
    return 1;
}

void ALG_CALL algui_font_dialog_measure(int32_t* out_w, int32_t* out_h) {
    if (out_w != nullptr) *out_w = kClientW;
    if (out_h != nullptr) *out_h = kClientH;
}

alg_widget ALG_CALL algui_font_dialog_part(alg_widget dialog, int32_t part) {
    FontDialogState* s = fd_of(dialog);
    if (s == 0) return 0;
    switch (part) {
        case ALGUI_FONT_DIALOG_PART_FAMILY_LIST: return s->list_family;
        case ALGUI_FONT_DIALOG_PART_STYLE_LIST:  return s->list_style;
        case ALGUI_FONT_DIALOG_PART_SIZE_LIST:   return s->list_size;
        case ALGUI_FONT_DIALOG_PART_COLOR:       return s->combo_color;
        case ALGUI_FONT_DIALOG_PART_SCRIPT:      return s->combo_script;
        case ALGUI_FONT_DIALOG_PART_SAMPLE:      return s->sample;
        case ALGUI_FONT_DIALOG_PART_STATUS:      return s->status;
        case ALGUI_FONT_DIALOG_PART_STRIKEOUT:   return s->check_strike;
        case ALGUI_FONT_DIALOG_PART_UNDERLINE:   return s->check_underline;
        case ALGUI_FONT_DIALOG_PART_OK:          return s->btn_ok;
        case ALGUI_FONT_DIALOG_PART_CANCEL:      return s->btn_cancel;
        case ALGUI_FONT_DIALOG_PART_APPLY:       return s->btn_apply;
        case ALGUI_FONT_DIALOG_PART_HELP:        return s->btn_help;
        default:                                 return 0;
    }
}

// 注册入口 1/1（参数与其它组件同一形；故意不带 ALG_API，不是公共 ABI）
int32_t algui_font_dialog_ctl_register_self(alg_engine engine) {
    alg_widget_class cls{};
    cls.struct_size = sizeof(cls);
    cls.class_name_utf8 = ALGUI_CLASS_FONT_DIALOG;
    cls.user_data_size = static_cast<uint32_t>(sizeof(FontDialogState));
    cls.flags = ALG_WCF_INTERACTIVE;
    cls.cursor = ALG_CURSOR_ARROW;
    cls.proc = &fd_proc;
    cls.user = nullptr;
    return alg_widget_class_register(engine, &cls) ? 1 : 0;
}

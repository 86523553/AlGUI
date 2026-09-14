// ============================================================================
//  AlGUI dashboard 示例 —— 无边框自绘标题栏的"现代后台"窗口
//
//  这个例子是照着 ExDUIR 的 demo_dashboard（V55 控制台）做的**观感复刻**，
//  目的不是做一个具体产品，而是把"这种窗口"需要的能力一条条用出来并断言：
//
//    v0.9 ①  窗体外观：ALG_WINDOW_FRAMELESS + 自绘标题栏 + 拖拽带 + 边缘缩放
//            + 窗口动作（最小化/最大化/置顶/关闭）+ DWM 圆角（Win11）
//    （后续切片：② 字体分级与省略号 ③ 滚轮与滚动/布局 ④ 表格/卡片/Toast/遮罩）
//
//  正常跑： algui_dashboard.exe                  → 显示窗口，可以拖标题栏、点三个按钮
//  自检跑： algui_dashboard.exe --selftest       → 离屏渲染 PNG + 一批状态断言
//          algui_dashboard.exe --window-selftest → 真窗口：窗口动作 + 命中测试 + 圆角/投影
// ============================================================================
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#  include <windows.h>
#endif

namespace {

// ---- 主题：两套色 + "按角色重新上色"（v0.9 ④）-----------------------------
//  为什么用"角色"而不是"控件指针表"：主题切换要能**递归重刷整棵控件树**，而
//  每个控件得知道自己该拿哪个色。做法是把角色写进控件的样式属性（`dash-role`），
//  于是重刷就是一个普通的树遍历 —— 加控件不用登记，切主题也不会漏。
//  值本身仍然只有一份：这些变量在切主题时被改写，创建时读的就是当前主题。
constexpr alg_color kMarker   {0, 255, 127, 255};

struct Theme {
    const char* name;
    alg_color canvas, sidebar, titlebar, line, card, text, dim, accent;
    alg_color nav_pill, chip, stripe, statusbar, hover_bg;
};

const Theme kThemeLight{
    "浅色",
    {244, 245, 247, 255},   // canvas
    {255, 255, 255, 255},   // sidebar
    {248, 249, 251, 255},   // titlebar
    {228, 231, 236, 255},   // line
    {255, 255, 255, 255},   // card
    {23, 26, 33, 255},      // text
    {138, 147, 163, 255},   // dim
    {79, 70, 229, 255},     // accent
    {238, 238, 252, 255},   // nav_pill
    {238, 238, 252, 255},   // chip
    {250, 250, 252, 255},   // stripe
    {248, 249, 251, 255},   // statusbar
    {229, 231, 236, 255},   // hover_bg
};
const Theme kThemeDark{
    "深色",
    {24, 26, 32, 255},
    {31, 34, 42, 255},
    {35, 38, 47, 255},
    {48, 52, 63, 255},
    {39, 43, 52, 255},
    {232, 234, 240, 255},
    {150, 158, 174, 255},
    {129, 122, 255, 255},
    {48, 51, 66, 255},
    {48, 51, 66, 255},
    {44, 48, 58, 255},
    {35, 38, 47, 255},
    {58, 62, 76, 255},
};

const Theme* g_theme = &kThemeLight;

// 当前主题的调色板（创建控件时读它；切主题时改写它，再按角色重刷）
alg_color kCanvas   {244, 245, 247, 255};   // 画布 #F4F5F7
alg_color kSidebar  {255, 255, 255, 255};   // 侧栏 #FFFFFF
alg_color kTitleBar {248, 249, 251, 255};   // 标题栏
alg_color kLine     {228, 231, 236, 255};   // 发丝分隔线
alg_color kCard     {255, 255, 255, 255};   // 卡片
alg_color kAccent   {79, 70, 229, 255};     // 主色 indigo #4F46E5
alg_color kTextMain {23, 26, 33, 255};      // 主文字
alg_color kTextDim  {138, 147, 163, 255};   // 次要文字 #8A93A3
/// 列表行的斑马纹（奇数行 / 偶数行）。行的底色由**行容器自己**画（切片 ③ 加的），
/// 于是"一行"同时是布局单元和视觉单元 —— 不用再往行里套一个面板控件。
alg_color kRowOdd   {250, 250, 252, 255};
alg_color kRowEven  {244, 245, 247, 255};

/// 主题角色：写进控件的 `dash-role` 样式属性，切主题时按它重新上色
enum Role {
    kRoleNone = 0,
    kRoleCanvas,
    kRoleSidebar,
    kRoleTitleBar,
    kRoleLine,
    kRoleCard,
    kRoleText,
    kRoleDim,
    kRoleAccentText,
    kRoleAccentBar,
    kRoleNavPill,
    kRoleNavButton,
    kRoleChip,
    kRoleStatusBar,
    kRoleWindowButton,
    kRoleCloseButton,
    kRoleTable,
    kRoleSegmented,
    kRoleRoleCount
};

const char* role_name(int32_t role) {
    static const char* names[] = {"",          "canvas",    "sidebar",  "titlebar",
                                 "line",      "card",      "text",     "dim",
                                 "accent-fg", "accent-bg", "nav-pill", "nav-btn",
                                 "chip",      "statusbar", "win-btn",  "close-btn",
                                 "table",     "segmented"};
    return (role > 0 && role < static_cast<int32_t>(kRoleRoleCount)) ? names[role] : "";
}

int32_t role_of(alg_widget* widget) {
    const char* name = alg_widget_style_string(widget, "dash-role", "", ALG_STYLE_ANY_STATE);
    if (name == nullptr || name[0] == '\0') return kRoleNone;
    for (int32_t i = 1; i < static_cast<int32_t>(kRoleRoleCount); ++i) {
        if (std::strcmp(name, role_name(i)) == 0) return i;
    }
    return kRoleNone;
}

void tag_role(alg_widget* widget, int32_t role) {
    if (widget != nullptr) alg_widget_set_style_string(widget, "dash-role", role_name(role), ALG_STYLE_ANY_STATE);
}

// ---- 排版分级（v0.9 ②）----------------------------------------------------
// 那个 V55 控制台的观感差异**主要来自排版**：正文雅黑、大数字 Bahnschrift、
// 路径等宽、图标用 Segoe Fluent Icons 的码位。字体名由 CMake 按平台注入
// （Linux 上没有前两套，退回系统字体 + 文本符号）。
// 正文 / 大数字 / 等宽的字体名由 CMake 按平台注入（见 CMakeLists 里 algui_dashboard 那段）。
// Linux 上没有 Segoe Fluent Icons 与 Bahnschrift，那边退回系统字体 + 文本符号。
#ifndef ALGUI_DASH_BODY_FONT_UTF8
#  define ALGUI_DASH_BODY_FONT_UTF8 "Microsoft YaHei UI"
#endif
#ifndef ALGUI_DASH_DISPLAY_FONT_UTF8
#  define ALGUI_DASH_DISPLAY_FONT_UTF8 "DejaVu Sans"
#endif
#ifndef ALGUI_DASH_MONO_FONT_UTF8
#  define ALGUI_DASH_MONO_FONT_UTF8 "DejaVu Sans Mono"
#endif

/// 窗口按钮的字形：有图标字体就用**码位**（矢量、任意 DPI 清晰、颜色跟着文字走），
/// 没有就用文本符号 —— 这就是"用图标字体当图标"的降级方式。
#if defined(ALGUI_DASH_ICON_FONT_UTF8)
/// 图标字体族（Windows 的 Segoe Fluent Icons）。存成变量而不是直接用宏：
/// 宏是字符串字面量，拿它跟 nullptr 比会触发 C4130（常量地址的逻辑操作）。
constexpr const char* kIconFont = ALGUI_DASH_ICON_FONT_UTF8;
constexpr const char* kGlyphMinimize = "\xEE\xA4\xA1";   // U+E921 ChromeMinimize
constexpr const char* kGlyphMaximize = "\xEE\xA4\xA2";   // U+E922 ChromeMaximize
constexpr const char* kGlyphClose    = "\xEE\xA2\xBB";   // U+E8BB ChromeClose
#else
constexpr const char* kIconFont = nullptr;
constexpr const char* kGlyphMinimize = "—";
constexpr const char* kGlyphMaximize = "□";
constexpr const char* kGlyphClose    = "✕";
#endif

constexpr float kSidebarW  = 220.0f;
constexpr float kTitleH    = 44.0f;
constexpr float kStatusH   = 34.0f;
constexpr float kButtonW   = 36.0f;      // 标题栏每个窗口按钮的宽度

alg_widget* g_status_line = nullptr;
alg_widget* g_toast_line = nullptr;
alg_widget* g_title_label = nullptr;   ///< 导航跟随要改它
alg_widget* g_nav_pill = nullptr;      ///< 选中的胶囊，导航时跟着挪
alg_widget* g_nav_bar = nullptr;       ///< 胶囊左边的竖条
alg_widget* g_nav_labels[8] = {};      ///< 导航项文字（跟随时要改颜色）
int32_t     g_nav_count = 0;
int32_t     g_active_nav = 0;
alg_widget* g_overlay = nullptr;       ///< 刷新时的遮罩
alg_widget* g_toast_area = nullptr;    ///< 提示的挂载区（内容区，不含状态栏）
alg_widget* g_table = nullptr;         ///< 列表视图
alg_widget* g_segmented = nullptr;     ///< 今日/本周/本月
alg_window* g_window = nullptr;      ///< 标题栏按钮要用它做窗口动作
int g_click_count = 0;
int32_t g_theme_index = 0;
float g_refresh_left = 0.0f;          ///< 遮罩还要显示多久（毫秒）
/// 自检采样点要用的矩形（布局结算之后才有值）：网格本身 / 四张卡 / 滚动列表视口
alg_rect g_grid_rect{};
alg_rect g_hero_rect{};
alg_rect g_stat_b_rect{};
alg_rect g_stat_c_rect{};
alg_rect g_list_card_rect{};
alg_rect g_url_card_rect{};
alg_rect g_list_rect{};
alg_widget* g_list_view = nullptr;   ///< 自检要往它里面注滚轮

[[maybe_unused]] void ALG_CALL on_any_click(alg_widget* widget, void* user) {
    ++g_click_count;
    const char* name = static_cast<const char*>(user);
    std::printf("[dashboard] 点击: %s（类型=%d）\n", name != nullptr ? name : "?", alg_widget_kind_of(widget));
}

// 标题栏三个按钮 → 窗口动作。**不是**弹个提示就算完：这才是"自绘标题栏"的用处。
void ALG_CALL on_minimize_click(alg_widget*, void*) {
    if (g_window != nullptr) alg_window_minimize(g_window);
}
void ALG_CALL on_maximize_click(alg_widget*, void*) {
    if (g_window != nullptr) alg_window_toggle_maximize(g_window);
}
void ALG_CALL on_close_click(alg_widget*, void*) {
    if (g_window != nullptr) alg_window_request_close(g_window);
}

// ---------------------------------------------------------------- 主题 ----
/// 把主题写进调色板变量（创建控件时读的就是它们）
void palette_from(const Theme& t) {
    kCanvas = t.canvas;
    kSidebar = t.sidebar;
    kTitleBar = t.titlebar;
    kLine = t.line;
    kCard = t.card;
    kAccent = t.accent;
    kTextMain = t.text;
    kTextDim = t.dim;
    kRowOdd = t.stripe;
    kRowEven = t.canvas;
}

/// 按角色重新上色（递归整棵树）。**这是主题切换的全部实现** ——
/// 控件在哪一层、是什么类都不用管，角色写在样式属性里，遍历到就按角色刷。
void activate_nav(alg_widget* root, int32_t index);   // 定义在后面（导航跟随）

void apply_theme_to(alg_widget* widget, const Theme& t) {
    if (widget == nullptr) return;
    switch (role_of(widget)) {
        case kRoleCanvas:      alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.canvas); break;
        case kRoleSidebar:     alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.sidebar); break;
        case kRoleTitleBar:    alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.titlebar); break;
        case kRoleLine:        alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.line); break;
        case kRoleCard:        alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.card); break;
        case kRoleStatusBar:   alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.statusbar); break;
        case kRoleText:        alg_widget_set_text_color(widget, t.text); break;
        case kRoleDim:         alg_widget_set_text_color(widget, t.dim); break;
        case kRoleAccentText:  alg_widget_set_text_color(widget, t.accent); break;
        case kRoleAccentBar:   alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.accent); break;
        case kRoleNavPill:     alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.nav_pill); break;
        case kRoleNavButton:
            // 导航项本体是**透明按钮**（负责命中与悬停），文字由它上面的 label 画 ——
            // 这样既能点、又能有 hover 反馈，而选中胶囊仍然是底下那块面板
            algui_icon_button_set_bg(widget, ALG_STATE_NORMAL, alg_color{0, 0, 0, 0});
            algui_icon_button_set_bg(widget, ALG_STATE_HOVER, t.hover_bg);
            break;
        case kRoleChip:        alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.chip); break;
        case kRoleWindowButton:
            algui_icon_button_set_bg(widget, ALG_STATE_NORMAL, t.titlebar);
            algui_icon_button_set_bg(widget, ALG_STATE_HOVER, t.hover_bg);
            algui_icon_button_set_fg(widget, ALG_STATE_NORMAL, t.dim);
            algui_icon_button_set_fg(widget, ALG_STATE_HOVER, t.text);
            break;
        case kRoleCloseButton:
            algui_icon_button_set_bg(widget, ALG_STATE_NORMAL, t.titlebar);
            algui_icon_button_set_bg(widget, ALG_STATE_HOVER, alg_color{220, 38, 38, 255});
            algui_icon_button_set_fg(widget, ALG_STATE_NORMAL, t.dim);
            algui_icon_button_set_fg(widget, ALG_STATE_HOVER, alg_color{255, 255, 255, 255});
            break;
        case kRoleTable:
            // 表格的每一层色都出自主题：底色、斑马纹、行线、表头、文字、滚动条
            alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.card);
            alg_widget_set_style_color_all(widget, ALGUI_STYLE_LIST_STRIPE, t.stripe);
            alg_widget_set_style_color_all(widget, ALGUI_STYLE_LIST_LINE_COLOR, t.line);
            alg_widget_set_style_color_all(widget, ALGUI_STYLE_LIST_HEADER_COLOR, t.titlebar);
            alg_widget_set_style_color_all(widget, ALGUI_STYLE_LIST_HEADER_TEXT_COLOR, t.dim);
            alg_widget_set_style_color_all(widget, ALGUI_STYLE_LIST_TEXT_COLOR, t.text);
            alg_widget_set_style_color_all(widget, ALGUI_STYLE_LIST_SELECT_COLOR, t.nav_pill);
            alg_widget_set_style_color_all(widget, ALGUI_STYLE_SCROLLBAR_COLOR, t.line);
            break;
        case kRoleSegmented:
            alg_widget_set_style_color_all(widget, ALG_STYLE_BACKGROUND, t.titlebar);
            alg_widget_set_style_color_all(widget, ALGUI_STYLE_SEGMENT_PILL, t.card);
            alg_widget_set_style_color_all(widget, ALGUI_STYLE_SEGMENT_TEXT, t.dim);
            alg_widget_set_style_color_all(widget, ALGUI_STYLE_SEGMENT_TEXT_ACTIVE, t.text);
            break;
        default:
            break;
    }
    const int32_t count = alg_widget_child_count(widget);
    for (int32_t i = 0; i < count; ++i) apply_theme_to(alg_widget_child_at(widget, i), t);
}

void switch_theme(alg_widget* root) {
    g_theme_index = (g_theme_index + 1) % 2;
    g_theme = g_theme_index == 0 ? &kThemeLight : &kThemeDark;
    palette_from(*g_theme);
    apply_theme_to(root, *g_theme);
    activate_nav(root, g_active_nav);       // 重刷会把导航文字统一刷成"次要色"，这里把选中项找回来
    if (g_toast_line != nullptr) {
        alg_widget_set_text(g_toast_line, g_theme->name[0] == '浅' ? "拖动标题栏可移动窗口" : "深色主题");
    }
}

void ALG_CALL on_theme_click(alg_widget*, void*) {
    if (g_window == nullptr) return;
    switch_theme(alg_window_root(g_window));
    char text[64];
    std::snprintf(text, sizeof(text), "已切到%s主题", g_theme->name);
    algui_toast_show(g_toast_area != nullptr ? g_toast_area : alg_window_root(g_window), text, 0);
}

// ------------------------------------------------------- 导航 / 表格 / 刷新 ----
void activate_nav(alg_widget* root, int32_t index);   // 定义在后面（主题切换与回调都要用）

/// 导航项点击：user = 行号 + 1
void ALG_CALL on_nav_click(alg_widget*, void* user) {
    if (g_window == nullptr) return;
    const int32_t index = static_cast<int32_t>(reinterpret_cast<intptr_t>(user)) - 1;
    activate_nav(alg_window_root(g_window), index);
}

/// 表格选中：状态行跟着报"选中了哪一行"（表格该有的联动）
void ALG_CALL on_row_select(alg_widget* table, int32_t index, void*) {
    if (g_status_line == nullptr) return;
    char text[80];
    std::snprintf(text, sizeof(text), "已选中第 %d 行（共 %d 行）", index + 1,
                  algui_list_view_row_count(table));
    alg_widget_set_text(g_status_line, text);
}

/// 分段控件（今日/本周/本月）：状态行跟着变
void ALG_CALL on_range_change(alg_widget*, int32_t index, void*) {
    if (g_status_line == nullptr) return;
    static const char* ranges[] = {"今日", "本周", "本月"};
    char text[64];
    std::snprintf(text, sizeof(text), "统计范围：%s", ranges[index]);
    alg_widget_set_text(g_status_line, text);
}

/// "刷新数据"：弹遮罩 + 转圈（模态），1.2 秒后自己收掉并弹一条成功提示。
/// 这两件事都由**逐帧推进**驱动（g_refresh_left 由 ticker 控件递减），
/// 所以它在真实消息循环和无头自检里都能跑 —— 自检只要注 tick 就行。
void ALG_CALL on_refresh_click(alg_widget*, void*) {
    if (g_window == nullptr || g_overlay == nullptr) return;
    alg_widget_set_visible(g_overlay, 1);
    g_refresh_left = 1200.0f;
}

/// "导出"：只弹一条信息提示（演示 toast 的叠放与自动消失）
void ALG_CALL on_export_click(alg_widget*, void*) {
    if (g_window == nullptr) return;
    algui_toast_show(g_toast_area != nullptr ? g_toast_area : alg_window_root(g_window),
                    "导出任务已创建（演示提示）", 0);
}

/// dashboard.ticker：一个"每帧问一次"的小控件 —— 遮罩的倒计时靠它推进。
/// 为什么要有它：窗口没有"每帧回调"这种 API，而动画本来就该由**控件自己**要帧
/// （ALG_WE_TICK 返回非 0 = 还要下一帧），这样倒计时结束帧调度就自然停了。
struct TickerState { uint32_t magic = 0; };
constexpr uint32_t kTickerMagic = 0x5449434bu;   // 'TICK'

int32_t ALG_CALL ticker_proc(alg_widget* self, int32_t event,
                             const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<TickerState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            state->magic = kTickerMagic;
            return 1;
        case ALG_WE_TICK: {
            if (g_refresh_left <= 0.0f) return 0;          // 没事做 → 不要帧
            g_refresh_left -= info->delta;
            if (g_refresh_left <= 0.0f) {
                g_refresh_left = 0.0f;
                if (g_overlay != nullptr) alg_widget_set_visible(g_overlay, 0);
                if (g_window != nullptr) {
                    algui_toast_show(g_toast_area != nullptr ? g_toast_area : alg_window_root(g_window),
                                        "数据已刷新（演示）", 1);
                }
                return 0;                                   // 收工，别再要帧
            }
            return 1;
        }
        default:
            return 0;
    }
}

// ---------------------------------------------------------------- 导航 ----
/// 导航跟随：胶囊、竖条、文字颜色、标题与状态行都跟着选中的那一项走。
/// 这就是"点哪儿亮哪儿"该有的样子 —— 而不是点了之后界面什么都不变。
void activate_nav(alg_widget* root, int32_t index) {
    if (index < 0 || index >= g_nav_count) return;
    g_active_nav = index;
    const float nav_top = 78.0f;
    const float y = nav_top + static_cast<float>(index) * 40.0f;
    if (g_nav_pill != nullptr) {
        alg_rect r = alg_widget_get_bounds(g_nav_pill);
        const alg_rect pill_rect{r.x, y, r.w, r.h};
        alg_widget_set_bounds(g_nav_pill, &pill_rect);
    }
    if (g_nav_bar != nullptr) {
        alg_rect r = alg_widget_get_bounds(g_nav_bar);
        const alg_rect bar_rect{r.x, y + 8.0f, r.w, r.h};
        alg_widget_set_bounds(g_nav_bar, &bar_rect);
    }
    for (int32_t i = 0; i < g_nav_count; ++i) {
        if (g_nav_labels[i] == nullptr) continue;
        alg_widget_set_text_color(g_nav_labels[i],
                                 i == index ? (*g_theme).accent : (*g_theme).dim);
    }
    if (g_title_label != nullptr) {
        static const char* titles[] = {"作品监控 · 实时跟踪 14 位作者的作品更新",
                                       "作者管理 · 14 位作者 · 3 个分组",
                                       "下载任务 · 2 个进行中 · 1 个排队",
                                       "数据统计 · 近 7 天同步 1024 条",
                                       "系统设置 · 本地配置"};
        alg_widget_set_text(g_title_label, titles[index]);
    }
    if (g_status_line != nullptr) {
        static const char* sounds[] = {"正在监控", "管理作者", "下载中", "看统计", "改配置"};
        char text[64];
        std::snprintf(text, sizeof(text), "%s · 等待开始", sounds[index]);
        alg_widget_set_text(g_status_line, text);
    }
    (void)root;
}

/// 小工具：建一个纯展示的圆角块（卡片外壳 / 徽章 / 分隔线都用它）
alg_widget* add_panel(alg_widget* parent, float x, float y, float w, float h, alg_color bg,
                      float radius) {
    const alg_rect rect{x, y, w, h};
    alg_widget* panel = alg_widget_create_ex(parent, "dashboard.panel", &rect);
    if (panel != nullptr) {
        alg_widget_set_style_color_all(panel, ALG_STYLE_BACKGROUND, bg);
        alg_widget_set_style_number(panel, ALG_STYLE_BORDER_RADIUS, radius, ALG_STYLE_ANY_STATE);
    }
    return panel;
}

alg_widget* add_label(alg_widget* parent, float x, float y, float w, float h, const char* text,
                      float size, alg_color color) {
    const alg_rect rect{x, y, w, h};
    alg_widget* label = alg_label_create(parent, &rect, text);
    alg_widget_set_font_size(label, size);
    alg_widget_set_text_color(label, color);
    return label;
}

/// "dashboard.panel"：一个只画圆角矩形的展示控件（= ExDUIR 那边的 uiBox）。
/// 它演示了扩展控件的下限：**一个类 + 30 行**就能给整套界面提供底板。
struct PanelState { uint32_t magic = 0; };
constexpr uint32_t kPanelMagic = 0x504E4C31u;   // 'PNL1'

int32_t ALG_CALL panel_proc(alg_widget* self, int32_t event,
                            const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<PanelState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            state->magic = kPanelMagic;
            return 1;
        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;
            const int32_t slot = alg_widget_get_state(self);
            const int32_t index = (slot >= 0 && slot < ALG_STATE_COUNT) ? slot : ALG_STATE_NORMAL;
            const alg_rect body = alg_widget_get_bounds(self);
            const alg_color bg = alg_widget_style_color(self, ALG_STYLE_BACKGROUND, kCard, index);
            const float radius = alg_widget_style_number(self, ALG_STYLE_BORDER_RADIUS, 12.0f,
                                                        ALG_STYLE_ANY_STATE);
            alg_canvas_fill_round_rect(canvas, &body, radius, bg);
            const float border_w = alg_widget_style_number(self, ALG_STYLE_BORDER_WIDTH, 0.0f,
                                                          ALG_STYLE_ANY_STATE);
            if (border_w > 0.0f) {
                const alg_color border = alg_widget_style_color(self, ALG_STYLE_BORDER_COLOR,
                                                               kLine, index);
                alg_canvas_stroke_round_rect(canvas, &body, radius, border, border_w);
            }
            return 1;
        }
        default:
            return 0;
    }
}

/// "dashboard.probe"：一个**只测量、不绘制**的小控件，专给自检用。
/// 为什么要有它：`alg_canvas_measure_text` 需要一个画布，而画布只在 paint 回调里才有 ——
/// 于是"换字体后排版真的变了"这件事只能在绘制路径上量。
struct ProbeState { uint32_t magic = 0; int32_t kind = 0; };
constexpr uint32_t kProbeMagic = 0x50524F42u;   // 'PROB'
float g_probe_width[3] = {0.0f, 0.0f, 0.0f};    ///< 0=默认 1=display 字族 2=display 字族+半粗

int32_t ALG_CALL probe_proc(alg_widget* self, int32_t event,
                            const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<ProbeState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            state->magic = kProbeMagic;
            state->kind = 0;
            return 1;
        case ALG_WE_PAINT: {
            if (info->canvas == nullptr) return 0;
            const alg_size size = alg_canvas_measure_text(info->canvas, self,
                                                          "作品监控 128 Workspace 中文", 0.0f);
            if (state->kind >= 0 && state->kind < 3) g_probe_width[state->kind] = size.w;
            return 0;                 // 什么都不画
        }
        default:
            return 0;
    }
}

} // namespace

int main(int argc, char** argv) {
    const bool self_test = (argc > 1 && std::strcmp(argv[1], "--selftest") == 0);
    const bool window_test = (argc > 1 && std::strcmp(argv[1], "--window-selftest") == 0);

    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = ALGUI_DASH_BODY_FONT_UTF8;
    engine_desc.default_font_size = 13.0f;
    alg_engine* engine = alg_engine_create(&engine_desc);
    if (engine == nullptr) {
        std::printf("[dashboard] 引擎创建失败: %s\n", alg_last_error(nullptr));
        return 1;
    }

    // 面板控件先注册（ExDUIR 那边的规矩也是"Ex_ObjRegister 必须在 Ex_Init 之后"）
    alg_widget_class panel_class{};
    panel_class.struct_size = sizeof(panel_class);
    panel_class.class_name_utf8 = "dashboard.panel";
    panel_class.user_data_size = sizeof(PanelState);
    panel_class.flags = 0;                       // 纯展示：不参与命中、不聚焦
    panel_class.cursor = ALG_CURSOR_ARROW;
    panel_class.proc = &panel_proc;
    alg_widget_class_register(engine, &panel_class);

    alg_widget_class probe_class{};
    probe_class.struct_size = sizeof(probe_class);
    probe_class.class_name_utf8 = "dashboard.probe";
    probe_class.user_data_size = sizeof(ProbeState);
    probe_class.flags = 0;
    probe_class.cursor = ALG_CURSOR_ARROW;
    probe_class.proc = &probe_proc;
    alg_widget_class_register(engine, &probe_class);

    algui_extras_register(engine);               // 扩展控件（按钮/开关/滑块…）

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.title_utf8 = "AlGUI 控制台 · 作品监控";
    window_desc.width = 1040;
    window_desc.height = 620;
    // 无边框：客户区 = 整窗，圆角与投影交给系统（DWM），画布保持不透明 → ClearType 文字清晰
    window_desc.flags = ALG_WINDOW_FRAMELESS;
    alg_window* window = alg_window_create(engine, &window_desc);
    if (window == nullptr) {
        std::printf("[dashboard] 窗口创建失败: %s\n", alg_last_error(engine));
        alg_engine_destroy(engine);
        return 1;
    }
    const alg_size client = alg_window_client_size(window);
    alg_widget* root = alg_window_root(window);

    // ---------------------------------------------------------------- 画布 ----
    const alg_rect all{0, 0, client.w, client.h};
    alg_widget* canvas = alg_widget_create_ex(root, "dashboard.panel", &all);
    alg_widget_set_style_color_all(canvas, ALG_STYLE_BACKGROUND, kCanvas);
    alg_widget_set_style_number(canvas, ALG_STYLE_BORDER_RADIUS, 0.0f, ALG_STYLE_ANY_STATE);
    tag_role(canvas, kRoleCanvas);

    // ---------------------------------------------------------------- 侧栏 ----
    alg_widget* sidebar = add_panel(root, 0, 0, kSidebarW, client.h, kSidebar, 0.0f);
    tag_role(sidebar, kRoleSidebar);
    alg_widget* divider = add_panel(root, kSidebarW - 1, 0, 1, client.h, kLine, 0.0f);
    tag_role(divider, kRoleLine);                                        // 发丝分隔线
    // 自检定位色块（客户区 (3,3) 起 6x6）：屏幕实拍时靠它在整屏里找到本窗口。
    // **只在自检时画** —— 正常跑的时候它就是个碍眼的绿点。
    if (self_test || window_test) add_panel(root, 3, 3, 6, 6, kMarker, 0.0f);

    // 排版测量探针（只在自检时建三个 1x1 的小控件）：靠它们在**绘制路径**上量宽度，
    // 证明"换字体/换字重之后排版真的变了"，而不是只把属性写进去躺着
    if (self_test || window_test) {
        for (int kind = 0; kind < 3; ++kind) {
            const alg_rect probe_rect{client.w - 4.0f - static_cast<float>(kind) * 2.0f,
                                      client.h - 4.0f, 1.0f, 1.0f};
            alg_widget* probe = alg_widget_create_ex(root, "dashboard.probe", &probe_rect);
            if (probe == nullptr) continue;
            auto* state = static_cast<ProbeState*>(alg_widget_user_data(probe));
            if (state != nullptr) state->kind = kind;
            // 探针 1 换 display 字族；探针 2 保持默认字族但加粗 ——
            // 为什么不给探针 2 也用 display 字族：Bahnschrift 的"半粗"是**独立的字族名**
            // （Bahnschrift SemiBold），请求 Bold 会回落成 Regular，那样断言的是字体的脾气、
            // 不是我们的实现。用一套真有粗体的字族（雅黑）才测得到"字重真的传到了后端"。
            if (kind == 1) alg_widget_set_font_family(probe, ALGUI_DASH_DISPLAY_FONT_UTF8);
            if (kind == 2) alg_widget_set_font_weight(probe, 700);
        }
    }

    // 品牌块：一个圆角方标 + 两行字
    alg_widget* brand = add_panel(root, 16, 16, 34, 34, kAccent, 10.0f);
    tag_role(brand, kRoleAccentBar);
    alg_widget* brand_title = add_label(root, 58, 14, 150, 20, "AlGUI 控制台", 14.0f, kTextMain);
    tag_role(brand_title, kRoleText);
    alg_widget* brand_sub = add_label(root, 58, 32, 150, 18, "作品监控 · 本地", 11.0f, kTextDim);
    tag_role(brand_sub, kRoleDim);

    // 导航项：选中项用一块淡色胶囊 + 左侧主色竖条。
    // **点得动**：点哪一项，胶囊/竖条/文字色/标题/状态行都跟着走（见 activate_nav）。
    const char* navs[] = {"作品监控", "作者管理", "下载任务", "数据统计", "系统设置"};
    const float nav_top = 78.0f;
    g_nav_count = 5;
    for (int i = 0; i < g_nav_count; ++i) {
        const float y = nav_top + static_cast<float>(i) * 40.0f;
        const bool active = (i == 0);
        if (active) {
            g_nav_pill = add_panel(root, 12, y, kSidebarW - 24, 34, alg_color{238, 238, 252, 255}, 9.0f);
            tag_role(g_nav_pill, kRoleNavPill);
            g_nav_bar = add_panel(root, 12, y + 8, 3, 18, kAccent, 1.5f);
            tag_role(g_nav_bar, kRoleAccentBar);
        }
        alg_widget* item = add_label(root, 30, y + 7, 160, 20, navs[i], 13.0f,
                                     active ? alg_color{67, 56, 202, 255} : kTextDim);
        g_nav_labels[i] = item;
        tag_role(item, active ? kRoleAccentText : kRoleDim);
        // 可点的那一层：一个**透明按钮**盖住整行（label 不参与命中，按钮才有 hover/点击）。
        // 它排在 label 前面 → 文字画在它上面，选中胶囊仍是底下那块面板。
        {
            const alg_rect hit_rect{6.0f, y - 3.0f, kSidebarW - 12.0f, 40.0f};
            alg_widget* hit = alg_widget_create_ex(root, ALGUI_CLASS_ICON_BUTTON, &hit_rect);
            if (hit != nullptr) {
                algui_icon_button_set_radius(hit, 9.0f);
                tag_role(hit, kRoleNavButton);
                // 行索引打包进 user 指针（1 基，0 表示"没有"）—— 不在 extras 里再引一层状态
                alg_widget_on_click(hit, &on_nav_click,
                                    reinterpret_cast<void*>(static_cast<intptr_t>(i + 1)));
                alg_widget_set_style_string(hit, "dash-nav", navs[i], ALG_STYLE_ANY_STATE);
            }
        }
    }
    alg_widget* live_line = add_label(root, 16, client.h - 44, 190, 18, "● 正在监控 · 14 位作者",
                                      12.0f, alg_color{22, 163, 74, 255});
    tag_role(live_line, kRoleNone);
    alg_widget* version = add_label(root, 16, client.h - 24, 190, 16, "v0.9 · AlGUI", 11.0f, kTextDim);
    tag_role(version, kRoleDim);

    // ------------------------------------------------------------ 标题栏 ----
    const float content_x = kSidebarW;
    const float content_w = client.w - kSidebarW;
    alg_widget* titlebar = add_panel(root, content_x, 0, content_w, kTitleH, kTitleBar, 0.0f);
    tag_role(titlebar, kRoleTitleBar);
    alg_widget* title_line = add_panel(root, content_x, kTitleH - 1, content_w, 1, kLine, 0.0f);
    tag_role(title_line, kRoleLine);
    // 标题栏文字：**半粗 + 省略号**（标题长了就裁成 "…"，而不是硬切半个字）
    alg_widget* title_label = add_label(root, content_x + 24, 12, 420, 22,
                                        "作品监控 · 实时跟踪 14 位作者的作品更新", 15.0f, kTextMain);
    alg_widget_set_font_weight(title_label, 600);
    alg_widget_set_text_ellipsis(title_label, 1);
    tag_role(title_label, kRoleText);
    g_title_label = title_label;

    // 主题切换按钮（在三个窗口按钮左边）：**一个按钮换一整套配色**，
    // 靠的是"角色 → 颜色"的树遍历（见 apply_theme_to），不是重建界面。
    {
        const alg_rect rect{content_x + content_w - kButtonW * 4 - 6, 8, kButtonW - 4, 28};
        alg_widget* theme_button = alg_widget_create_ex(root, ALGUI_CLASS_ICON_BUTTON, &rect);
        alg_widget_set_text(theme_button, "◐");
        alg_widget_set_font_size(theme_button, 14.0f);
        algui_icon_button_set_radius(theme_button, 6.0f);
        alg_widget_on_click(theme_button, &on_theme_click, nullptr);
        tag_role(theme_button, kRoleWindowButton);
    }

    // 三个窗口按钮：最小化 / 最大化 / 关闭。
    // 字形来自**图标字体**（有的话），所以不用素材、任意 DPI 清晰、颜色跟着文字色走。
    // 注意它们**必须**真的接上窗口动作 —— 否则就是"看得见、点不动的"假按钮。
    const char* titles[] = {kGlyphMinimize, kGlyphMaximize, kGlyphClose};
    alg_click_fn actions[] = {&on_minimize_click, &on_maximize_click, &on_close_click};
    const char* names[] = {"最小化", "最大化", "关闭"};
    for (int i = 0; i < 3; ++i) {
        const alg_rect rect{content_x + content_w - kButtonW * (3 - i) - 6, 8, kButtonW - 4, 28};
        alg_widget* button = alg_widget_create_ex(root, ALGUI_CLASS_ICON_BUTTON, &rect);
        alg_widget_set_text(button, titles[i]);
        if (kIconFont != nullptr) {
            alg_widget_set_font_family(button, kIconFont);
            alg_widget_set_font_size(button, 11.0f);      // 图标字体按字号缩放
        } else {
            alg_widget_set_font_size(button, 13.0f);
        }
        algui_icon_button_set_bg(button, ALG_STATE_NORMAL, kTitleBar);
        algui_icon_button_set_bg(button, ALG_STATE_HOVER,
                                 i == 2 ? alg_color{220, 38, 38, 255} : alg_color{229, 231, 236, 255});
        // 前景色必须显式给：图标按钮默认是浅色文字（给深色底用的），在浅色标题栏上会"隐身"
        algui_icon_button_set_fg(button, ALG_STATE_NORMAL, kTextDim);
        algui_icon_button_set_fg(button, ALG_STATE_HOVER,
                                 i == 2 ? alg_color{255, 255, 255, 255} : kTextMain);
        algui_icon_button_set_radius(button, 6.0f);
        alg_widget_on_click(button, actions[i], const_cast<char*>(names[i]));
        tag_role(button, i == 2 ? kRoleCloseButton : kRoleWindowButton);
    }

    // 拖拽带：标题栏**除去**右侧四个按钮的那条带子（按钮必须还能点，所以要让开）
    alg_rect drag_band{content_x, 0, content_w - kButtonW * 4 - 12, kTitleH};
    alg_window_set_drag_band(window, &drag_band);
    alg_window_set_resize_border(window, 6);

    // ------------------------------------------------------ 内容区：Bento 网格 ----
    //  这一块以前是手算绝对坐标（窗口一改尺寸就得重调），现在是**网格容器**：
    //    * `fill-parent` 让它撑满窗口（减去标题栏/状态栏/侧栏）—— 改尺寸下一帧自动跟上
    //    * 每张卡用 grid-col / grid-col-span 声明自己占几列几行，位置由容器算
    //  这就是"那个 demo 手写 g_lay 登记表"换成声明式的地方。
    const alg_rect content_rect{kSidebarW + 16.0f, kTitleH + 12.0f,
                                client.w - kSidebarW - 32.0f,
                                client.h - kTitleH - kStatusH - 24.0f};
    alg_widget* grid = alg_widget_create_ex(root, ALGUI_CLASS_GRID, &content_rect);
    alg_widget_set_style_number(grid, ALGUI_STYLE_GRID_COLUMNS, 12.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(grid, ALGUI_STYLE_GAP, 12.0f, ALG_STYLE_ANY_STATE);
    g_grid_rect = content_rect;

    /// 卡面矩形：`add_card` 返回的是**卡内列**，它的父控件才是卡本身
    /// （这里顺手把控件树查询用上了：parent 是 v0.9 ③ 新加的公共 ABI）
    auto card_rect_of = [](alg_widget* column) -> alg_rect {
        alg_widget* card = alg_widget_parent(column);
        return card != nullptr ? alg_widget_get_bounds(card) : alg_rect{0, 0, 0, 0};
    };

    /// 往网格里加一张卡：卡片自己只声明"占第几列、跨几列、第几行"，位置由容器算。
    /// 每张卡内部再放一个**列容器**（fill-parent + 留白），卡片里的文字都挂在列上 ——
    /// 于是"卡片被网格挪了"时卡内文字跟着挪，窗口改尺寸整页自动重排（不用手算任何坐标）。
    auto add_card = [&](float col, float col_span, float row, float height, float margin) -> alg_widget* {
        const alg_rect r{0.0f, 0.0f, 10.0f, height};
        alg_widget* card = add_panel(grid, r.x, r.y, r.w, r.h, kCard, 14.0f);
        if (card == nullptr) return nullptr;
        alg_widget_set_style_number(card, ALGUI_STYLE_GRID_COL, col, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(card, ALGUI_STYLE_GRID_COL_SPAN, col_span, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(card, ALGUI_STYLE_GRID_ROW, row, ALG_STYLE_ANY_STATE);
        const alg_rect inner{0.0f, 0.0f, 10.0f, 10.0f};
        alg_widget* column = alg_widget_create_ex(card, ALGUI_CLASS_COLUMN, &inner);
        if (column != nullptr) {
            alg_widget_set_style_number(column, ALGUI_STYLE_FILL_PARENT, 1.0f, ALG_STYLE_ANY_STATE);
            alg_widget_set_style_number(column, ALGUI_STYLE_FILL_MARGIN, margin, ALG_STYLE_ANY_STATE);
            alg_widget_set_style_number(column, ALGUI_STYLE_GAP, 4.0f, ALG_STYLE_ANY_STATE);
        }
        tag_role(card, kRoleCard);          // 卡片底色随主题走
        algui_layout_apply(grid);           // 立刻结算，调用方才能拿到最终坐标
        return column;                      // 返回"卡内列"，文字往里加
    };

    /// 往卡内列里加一行文字（宽度交给列容器、高度自己定）
    auto add_line = [&](alg_widget* column, const char* text, float size, alg_color color,
                        float height, bool display_font = false, bool dim = false) -> alg_widget* {
        if (column == nullptr) return nullptr;
        const alg_rect r{0.0f, 0.0f, 0.0f, height};
        alg_widget* label = alg_label_create(column, &r, text);
        if (label == nullptr) return nullptr;
        alg_widget_set_font_size(label, size);
        alg_widget_set_text_color(label, color);
        if (display_font) {
            alg_widget_set_font_family(label, ALGUI_DASH_DISPLAY_FONT_UTF8);
            alg_widget_set_font_weight(label, 600);
        }
        if (dim) alg_widget_set_text_ellipsis(label, 1);
        return label;
    };

    // 主卡：占 5 列（仪表盘的主角）
    {
        alg_widget* hero = add_card(0.0f, 5.0f, 0.0f, 150.0f, 16.0f);
        tag_role(add_line(hero, "实时监控", 11.0f, alg_color{67, 56, 202, 255}, 18.0f),
                 kRoleAccentText);
        tag_role(add_line(hero, "14", 34.0f, kTextMain, 46.0f, /*display*/ true), kRoleText);
        tag_role(add_line(hero, "位作者正在跟踪", 12.0f, kTextDim, 20.0f), kRoleDim);
        tag_role(add_line(hero, "今日已同步 128 条作品，3 个下载任务进行中", 11.0f, kTextDim, 20.0f),
                 kRoleDim);
        g_hero_rect = card_rect_of(hero);      // 自检采样用
    }

    // 两张小卡：各占 3 列 / 4 列（高度按内容定：18 + 4 + 26 = 48 ≤ 70 - 2*10）
    {
        alg_widget* card_b = add_card(5.0f, 3.0f, 0.0f, 70.0f, 10.0f);
        tag_role(add_line(card_b, "今日新作品", 11.0f, kTextDim, 18.0f), kRoleDim);
        tag_role(add_line(card_b, "128", 22.0f, kTextMain, 26.0f, /*display*/ true), kRoleText);
        g_stat_b_rect = card_rect_of(card_b);

        alg_widget* card_c = add_card(8.0f, 4.0f, 0.0f, 70.0f, 10.0f);
        tag_role(add_line(card_c, "已下载", 11.0f, kTextDim, 18.0f), kRoleDim);
        tag_role(add_line(card_c, "1024", 22.0f, kTextMain, 26.0f, /*display*/ true), kRoleText);
        g_stat_c_rect = card_rect_of(card_c);
    }

    // 列表卡（第 2 行，占 9 列）：标题 + 分段控件 + **列表视图**（30 行作品，能滚能选）。
    // 高度不是拍出来的：内容区总高 - 第 1 行高 - gap = 这一行该占多少，
    // 于是"窗口多高，列表就多高"—— 用不着再手算一遍坐标。
    const float row0_h = 150.0f;
    const float content_h = client.h - kTitleH - kStatusH - 24.0f;
    const float row1_h = content_h - row0_h - 12.0f;   // 减去两行之间的那一个 gap
    {
        alg_widget* list_card = add_card(0.0f, 9.0f, 1.0f, row1_h, 12.0f);
        tag_role(alg_widget_parent(list_card), kRoleCard);
        g_list_card_rect = card_rect_of(list_card);

        // 工具栏：左边标题、右边分段控件（今日/本周/本月）—— 行容器里套两个控件，
        // 演示"容器套容器"（列 → 行 → 分段控件）不用任何手算坐标
        const alg_rect toolbar_rect{0.0f, 0.0f, 0.0f, 24.0f};
        alg_widget* toolbar = alg_widget_create_ex(list_card, ALGUI_CLASS_ROW, &toolbar_rect);
        if (toolbar != nullptr) {
            alg_widget_set_style_number(toolbar, ALGUI_STYLE_GAP, 8.0f, ALG_STYLE_ANY_STATE);
            const alg_rect heading_rect{0.0f, 0.0f, 120.0f, 24.0f};
            alg_widget* heading = alg_label_create(toolbar, &heading_rect,
                                                   "作品列表");
            alg_widget_set_font_size(heading, 13.0f);
            alg_widget_set_text_color(heading, kTextMain);
            tag_role(heading, kRoleText);
            const alg_rect seg_rect{0.0f, 0.0f, 210.0f, 24.0f};
            alg_widget* seg = alg_widget_create_ex(toolbar, ALGUI_CLASS_SEGMENTED, &seg_rect);
            if (seg != nullptr) {
                algui_segmented_add(seg, "今日");
                algui_segmented_add(seg, "本周");
                algui_segmented_add(seg, "本月");
                algui_segmented_set_selected(seg, 0);
                algui_segmented_on_change(seg, &on_range_change, nullptr);
                tag_role(seg, kRoleSegmented);
                g_segmented = seg;
            }
        }

        // 表格：本体自己画表头/行/滚动条（行不是控件 —— 见 extras 里的设计说明）。
        // 视口高度由列容器算（宽度也是），这里只声明"我要占多高"。
        const alg_rect table_rect{0.0f, 0.0f, 0.0f, row1_h - 24.0f - 24.0f - 4.0f};
        alg_widget* table = alg_widget_create_ex(list_card, ALGUI_CLASS_LIST_VIEW, &table_rect);
        g_table = table;
        if (table != nullptr) {
            alg_widget_set_font_size(table, 12.0f);
            const float widths[4] = {200.0f, 0.0f, 96.0f, 90.0f};
            const char* column_titles[4] = {"作品", "作者", "状态", "大小"};
            algui_list_view_set_columns(table, widths, column_titles, 4);
            algui_list_view_set_column_align(table, 3, ALG_ALIGN_RIGHT);
            algui_list_view_on_select(table, &on_row_select, nullptr);
            alg_widget_set_style_number(table, ALGUI_STYLE_LIST_ROW_HEIGHT, 34.0f, ALG_STYLE_ANY_STATE);
            alg_widget_set_style_number(table, ALGUI_STYLE_SCROLL_STEP, 34.0f, ALG_STYLE_ANY_STATE);
            alg_widget_set_style_number(table, ALGUI_STYLE_SCROLLBAR_WIDTH, 4.0f, ALG_STYLE_ANY_STATE);
            alg_widget_set_style_number(table, ALGUI_STYLE_LIST_HEADER_HEIGHT, 26.0f, ALG_STYLE_ANY_STATE);
            tag_role(table, kRoleTable);
            for (int i = 0; i < 30; ++i) {
                char name[48], size[32];
                std::snprintf(name, sizeof(name), "作品 #%02d · 演示行", i + 1);
                std::snprintf(size, sizeof(size), "%d.%d MB", i % 9 + 1, i % 10);
                const bool watching = (i % 3) == 0;
                const char* cells[4] = {name, "演示作者", watching ? "监控中" : "等待中", size};
                const int32_t row = algui_list_view_add_row(table, cells, 4);
                if (row >= 0) {
                    algui_list_view_set_cell_color(table, row, 2,
                                                   watching ? alg_color{22, 163, 74, 255} : kTextDim);
                }
            }
            g_list_view = table;
        }
    }

    // 右下的"作者链接"卡（第 2 行，占 3 列）：等宽 + 省略号
    {
        alg_widget* url_card = add_card(9.0f, 3.0f, 1.0f, row1_h, 14.0f);
        tag_role(alg_widget_parent(url_card), kRoleCard);
        g_url_card_rect = card_rect_of(url_card);
        alg_widget* url_title = add_line(url_card, "作者链接", 11.0f, kTextDim, 18.0f);
        tag_role(url_title, kRoleDim);
        alg_widget* url = add_line(url_card, "https://www.douyin.com/user/MS4wLjABAAAAH7xQ2mVv9k1pLdT3nR8sYcZbWq",
                                   11.0f, alg_color{79, 70, 229, 255}, 18.0f);
        if (url != nullptr) {
            alg_widget_set_font_family(url, ALGUI_DASH_MONO_FONT_UTF8);   // 路径/链接用等宽
            alg_widget_set_text_ellipsis(url, 1);                        // 单行裁成 "…"
            tag_role(url, kRoleAccentText);
        }
    }

    // 布局是"绘制时结算"的，但自检要在绘制之前就拿到正确坐标（像素采样要用），
    // 所以这里显式整棵子树结算一次 —— 这就是 algui_layout_apply 存在的意义。
    algui_layout_apply(root);

    // ------------------------------------------------------------ 状态栏 ----
    // 提示的挂载区：内容区（不含标题栏与状态栏）。为什么不直接挂在 root 上 ——
    // 那样提示会压在状态栏的按钮上（右下角正好是"刷新/导出"）。
    // 这里就是一个**透明的普通面板**：toast 往里叠、点击它自己收走，别的什么都不做。
    g_toast_area = add_panel(root, content_x, kTitleH, content_w, client.h - kTitleH - kStatusH,
                             alg_color{0, 0, 0, 0}, 0.0f);

    alg_widget* status_top = add_panel(root, content_x, client.h - kStatusH, content_w, 1, kLine, 0.0f);
    tag_role(status_top, kRoleLine);
    alg_widget* status_bg = add_panel(root, content_x, client.h - kStatusH + 1, content_w,
                                      kStatusH - 1, kTitleBar, 0.0f);
    tag_role(status_bg, kRoleStatusBar);
    g_status_line = add_label(root, content_x + 24, client.h - kStatusH + 9, 400, 18,
                              "已暂停 · 等待开始", 12.0f, kTextMain);
    tag_role(g_status_line, kRoleText);
    g_window = window;   // 标题栏按钮要在回调里用它
    g_toast_line = add_label(root, content_x + content_w - 260, client.h - kStatusH + 9, 240, 18,
                             "拖动标题栏可移动窗口", 11.0f, kTextDim);
    tag_role(g_toast_line, kRoleDim);

    // 状态栏右侧两个真按钮：一个弹遮罩+转圈（"刷新数据"），一个弹提示（"导出"）
    {
        const alg_rect refresh_rect{content_x + content_w - 210.0f, client.h - kStatusH + 6.0f, 92.0f, 24.0f};
        alg_widget* refresh = alg_button_create(root, &refresh_rect, "刷新数据");
        alg_widget_set_font_size(refresh, 12.0f);
        alg_widget_on_click(refresh, &on_refresh_click, nullptr);
        const alg_rect export_rect{content_x + content_w - 110.0f, client.h - kStatusH + 6.0f, 78.0f, 24.0f};
        alg_widget* export_button = alg_button_create(root, &export_rect, "导出");
        alg_widget_set_font_size(export_button, 12.0f);
        alg_widget_on_click(export_button, &on_export_click, nullptr);
    }

    // 遮罩 + 转圈 + "正在刷新"文字（默认隐藏；点"刷新数据"时亮起来，1.2 秒后自动收掉）
    {
        const alg_rect mask_rect{0.0f, 0.0f, client.w, client.h};
        g_overlay = alg_widget_create_ex(root, ALGUI_CLASS_OVERLAY, &mask_rect);
        if (g_overlay != nullptr) {
            alg_widget_set_style_color_all(g_overlay, ALGUI_STYLE_OVERLAY_MASK,
                                           alg_color{15, 18, 25, 110});
            const alg_rect spinner_rect{0.0f, 0.0f, 40.0f, 40.0f};
            alg_widget* spinner = alg_widget_create_ex(g_overlay, ALGUI_CLASS_SPINNER, &spinner_rect);
            if (spinner != nullptr) {
                alg_widget_set_style_color_all(spinner, ALGUI_STYLE_SPINNER_COLOR, kAccent);
            }
            alg_widget_set_visible(g_overlay, 0);
        }
    }

    // ticker：驱动遮罩倒计时（见 ticker_proc）
    {
        const alg_rect ticker_rect{client.w - 2.0f, client.h - 2.0f, 1.0f, 1.0f};
        alg_widget_class ticker_class{};
        ticker_class.struct_size = sizeof(ticker_class);
        ticker_class.class_name_utf8 = "dashboard.ticker";
        ticker_class.user_data_size = sizeof(TickerState);
        ticker_class.flags = 0;
        ticker_class.cursor = ALG_CURSOR_ARROW;
        ticker_class.proc = &ticker_proc;
        alg_widget_class_register(engine, &ticker_class);
        alg_widget_create_ex(root, "dashboard.ticker", &ticker_rect);
    }

    // 建完之后**按角色刷一遍**：创建时给的是"当时的调色板"，而角色里还带着那些
    // 只能成套给的东西（表格的斑马纹/表头色、分段控件的药丸色、图标按钮的悬停色）。
    // 这一步是幂等的 —— 于是"初始状态"和"切过一次主题之后"长得完全一样。
    apply_theme_to(root, *g_theme);

    int exit_code = 0;
    if (self_test || window_test) {
        int failures = 0;
        auto check = [&failures](bool ok, const char* name, const std::string& detail = {}) {
            std::printf("[dashboard] %-46s %s%s%s\n", name, ok ? "OK" : "不符 ✘",
                        detail.empty() ? "" : "  ", detail.c_str());
            if (!ok) ++failures;
        };

        // 1) 形态与初始状态
        check(alg_window_is_maximized(window) == 0, "初始不是最大化");
        check(static_cast<int>(client.w) == window_desc.width && static_cast<int>(client.h) == window_desc.height,
              "无边框窗口的客户区 = 请求尺寸（没有系统边框占掉一圈）",
              std::to_string(static_cast<int>(client.w)) + "x" +
                  std::to_string(static_cast<int>(client.h)));

        // 2) 窗口动作：最大化 → 客户区变大 → 还原
        if (window_test) {
            alg_window_show(window);
            alg_window_toggle_maximize(window);
            const int maximized = alg_window_is_maximized(window);
            const alg_size big = alg_window_client_size(window);
            check(maximized == 1 && big.w >= client.w, "最大化生效（客户区跟着变大）",
                  std::to_string(static_cast<int>(big.w)) + "x" +
                      std::to_string(static_cast<int>(big.h)));
            alg_window_toggle_maximize(window);
            check(alg_window_is_maximized(window) == 0, "再点一次还原");

            // 3) 置顶（监控类工具常驻前台）
            const int topmost_on = alg_window_toggle_topmost(window);
            const int topmost_off = alg_window_toggle_topmost(window);
            check(topmost_on == 1 && topmost_off == 0, "置顶可开可关",
                  std::to_string(topmost_on) + "→" + std::to_string(topmost_off));
        }

#if defined(_WIN32)
        // 4) 拖拽带与缩放边：直接问系统 WM_NCHITTEST 怎么说（这是"自绘标题栏能不能拖"的判据）
        if (window_test) {
            HWND hwnd = static_cast<HWND>(alg_window_native_handle(window));
            if (hwnd != nullptr) {
                auto hit_test = [hwnd](int client_x, int client_y) -> LRESULT {
                    POINT pt{client_x, client_y};
                    ::ClientToScreen(hwnd, &pt);
                    return ::SendMessageW(hwnd, WM_NCHITTEST, 0,
                                          MAKELPARAM(pt.x, pt.y));
                };
                const LRESULT in_band = hit_test(static_cast<int>(content_x) + 60, 20);
                const LRESULT on_button = hit_test(static_cast<int>(client.w) - 30, 20);
                const LRESULT on_left_edge = hit_test(1, 300);
                const LRESULT in_client = hit_test(static_cast<int>(content_x) + 60, 300);
                check(in_band == HTCAPTION, "拖拽带内 → HTCAPTION（能拖窗口）",
                      std::to_string(static_cast<long>(in_band)));
                check(on_button == HTCLIENT, "窗口按钮区不在拖拽带内 → HTCLIENT（还能点）",
                      std::to_string(static_cast<long>(on_button)));
                check(on_left_edge == HTLEFT, "左边缘 → HTLEFT（能缩放）",
                      std::to_string(static_cast<long>(on_left_edge)));
                check(in_client == HTCLIENT, "内容区 → HTCLIENT",
                      std::to_string(static_cast<long>(in_client)));

                // 5) 圆角与投影：**离屏渲染看不见它们**（DWM 只在真窗口上做），
                //    所以从屏幕上抓窗口所在的一小块回来，直接看四个角。
                //    这块抓图也顺手落盘成 BMP，供人眼复核"像不像那种窗口"。
                auto dwm_corner_round = [hwnd]() -> int {
                    using GetAttrFn = HRESULT(WINAPI*)(HWND, DWORD, LPVOID, DWORD);
                    const HMODULE dwm = ::LoadLibraryW(L"dwmapi.dll");
                    if (dwm == nullptr) return -1;
                    int value = 0;
                    const auto get_attr = reinterpret_cast<GetAttrFn>(
                        ::GetProcAddress(dwm, "DwmGetWindowAttribute"));
                    if (get_attr != nullptr) {
                        const DWORD kCornerPreference = 33;      // DWMWA_WINDOW_CORNER_PREFERENCE
                        if (FAILED(get_attr(hwnd, kCornerPreference, &value, sizeof(value)))) {
                            value = -1;
                        }
                    }
                    ::FreeLibrary(dwm);
                    return value;
                };

                // 4b) 边框与圆角：**从屏幕上抓回来，自己找窗口**。
                //     抓屏的两个假设都不牢靠：① 窗口不一定在 (0,0)，② 不一定在最前
                //     （这台机器上就有别的窗口盖着它）；而且我们的窗口是 **DXGI flip-model
                //     表面**，GDI 的 BitBlt/PrintWindow 根本读不到内容（实测全黑）。
                //     做法：客户区左上角画一个独一无二的"定位色块"，在整屏抓图里找到它 ——
                //     它的位置就是客户区原点；其余断言全部相对它算，找不到就如实跳过。
                const int vx = ::GetSystemMetrics(SM_XVIRTUALSCREEN);
                const int vy = ::GetSystemMetrics(SM_YVIRTUALSCREEN);
                const int vw = ::GetSystemMetrics(SM_CXVIRTUALSCREEN);
                const int vh = ::GetSystemMetrics(SM_CYVIRTUALSCREEN);

                // 先把它提到最前（ShowWindow 不给前台权），再等 DWM 合成落地
                ::SetForegroundWindow(hwnd);
                ::SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
                // 诊断：窗口到底可不可见、在哪儿 —— 抓不到东西时这行能省一次瞎猜
                {
                    RECT rc{};
                    ::GetWindowRect(hwnd, &rc);
                    std::printf("[dashboard] 抓屏前：visible=%d iconic=%d zoomed=%d rect=%ld,%ld %ldx%ld\n",
                                ::IsWindowVisible(hwnd) ? 1 : 0, ::IsIconic(hwnd) ? 1 : 0,
                                ::IsZoomed(hwnd) ? 1 : 0, static_cast<long>(rc.left),
                                static_cast<long>(rc.top), static_cast<long>(rc.right - rc.left),
                                static_cast<long>(rc.bottom - rc.top));
                }
                ::InvalidateRect(hwnd, nullptr, FALSE);
                ::UpdateWindow(hwnd);
                if (HMODULE dwm = ::LoadLibraryW(L"dwmapi.dll")) {
                    using FlushFn = HRESULT(WINAPI*)();
                    if (auto flush = reinterpret_cast<FlushFn>(::GetProcAddress(dwm, "DwmFlush"))) {
                        flush();
                    }
                    ::FreeLibrary(dwm);
                }
                ::Sleep(120);

                HDC screen_dc = ::CreateDCW(L"DISPLAY", nullptr, nullptr, nullptr);
                HDC mem_dc = ::CreateCompatibleDC(screen_dc);
                HBITMAP shot = ::CreateCompatibleBitmap(screen_dc, vw, vh);
                HGDIOBJ old_bitmap = ::SelectObject(mem_dc, shot);
                ::BitBlt(mem_dc, 0, 0, vw, vh, screen_dc, vx, vy, SRCCOPY);

                BITMAPINFO bmi{};
                bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth = vw;
                bmi.bmiHeader.biHeight = -vh;                    // 自上而下
                bmi.bmiHeader.biPlanes = 1;
                bmi.bmiHeader.biBitCount = 32;
                bmi.bmiHeader.biCompression = BI_RGB;
                std::vector<uint8_t> pixels(static_cast<size_t>(vw) * vh * 4u, 0);
                const int lines = ::GetDIBits(mem_dc, shot, 0, static_cast<UINT>(vh),
                                             pixels.data(), &bmi, DIB_RGB_COLORS);

                ::SelectObject(mem_dc, old_bitmap);
                ::DeleteObject(shot);
                ::DeleteDC(mem_dc);
                ::DeleteDC(screen_dc);    // CreateDC 出来的要用 DeleteDC

                if (lines != 0) {
                    auto at = [&](int x, int y) {
                        const size_t i = (static_cast<size_t>(y) * vw + x) * 4u;
                        return alg_color{pixels[i + 2], pixels[i + 1], pixels[i + 0], pixels[i + 3]};
                    };
                    auto same = [](alg_color a, alg_color b, int tol) {
                        return std::abs(a.r - b.r) <= tol && std::abs(a.g - b.g) <= tol &&
                               std::abs(a.b - b.b) <= tol;
                    };
                    auto hex = [](alg_color c) {
                        char buf[16];
                        std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", c.r, c.g, c.b);
                        return std::string(buf);
                    };

                    // 落一份整屏 BMP 供人眼复核（"像不像那种窗口"最终还是要看一眼）
                    {
                        const int row_bytes = vw * 3;
                        const int padding = (4 - (row_bytes % 4)) % 4;
                        const int stride = row_bytes + padding;
                        std::ofstream file("algui_dashboard_screen.bmp", std::ios::binary);
                        if (file) {
                            const uint32_t data_size = static_cast<uint32_t>(stride) * vh;
                            uint8_t header[54] = {};
                            header[0] = 'B'; header[1] = 'M';
                            const uint32_t file_size = 54u + data_size, offset = 54u, dib = 40u;
                            const int32_t bw = vw, bh = vh;
                            const uint16_t planes = 1, bpp = 24;
                            std::memcpy(&header[2], &file_size, 4);
                            std::memcpy(&header[10], &offset, 4);
                            std::memcpy(&header[14], &dib, 4);
                            std::memcpy(&header[18], &bw, 4);
                            std::memcpy(&header[22], &bh, 4);
                            std::memcpy(&header[26], &planes, 2);
                            std::memcpy(&header[28], &bpp, 2);
                            std::memcpy(&header[34], &data_size, 4);
                            file.write(reinterpret_cast<const char*>(header), sizeof(header));
                            std::vector<uint8_t> row(static_cast<size_t>(stride), 0);
                            for (int y = vh - 1; y >= 0; --y) {
                                for (int x = 0; x < vw; ++x) {
                                    const size_t src = (static_cast<size_t>(y) * vw + x) * 4u;
                                    row[static_cast<size_t>(x) * 3u + 0u] = pixels[src + 0u];
                                    row[static_cast<size_t>(x) * 3u + 1u] = pixels[src + 1u];
                                    row[static_cast<size_t>(x) * 3u + 2u] = pixels[src + 2u];
                                }
                                file.write(reinterpret_cast<const char*>(row.data()), stride);
                            }
                            file.close();
                            std::printf("[dashboard] 整屏实拍 -> algui_dashboard_screen.bmp（人眼复核用）\n");
                        }
                    }

                    // 找定位色块（客户区 (3,3) 处那个 6x6 色块）
                    int origin_x = -1, origin_y = -1;
                    for (int y = 0; y < vh && origin_x < 0; ++y) {
                        for (int x = 0; x < vw; ++x) {
                            if (same(at(x, y), kMarker, 0)) {
                                origin_x = x;
                                origin_y = y;
                                break;
                            }
                        }
                    }

                    if (origin_x < 0) {
                        std::printf("[dashboard] 屏幕实拍：找不到定位色块 —— 窗口此刻被别的窗口"
                                    "盖住了（或合成还没落地）。边框/圆角这几项跳过；"
                                    "窗口动作与 WM_NCHITTEST 那几条不受影响，已经验过。\n");
                    } else {
                        // 定位色块在客户区 (3,3)，所以客户区原点 = 色块位置 - 3
                        const int ox = origin_x - 3;
                        const int oy = origin_y - 3;
                        // 尺寸用**创建时**的客户区（最大化那一步已经还原，尺寸回到原样）
                        const int win_w = static_cast<int>(client.w);
                        const int win_h = static_cast<int>(client.h);
                        std::printf("[dashboard] 屏幕实拍：窗口客户区原点 = (%d,%d)（靠定位色块找到的）\n",
                                    ox, oy);
                        check(same(at(ox + 1, oy + win_h / 2), kSidebar, 4),
                              "实拍：左边中点就是侧栏白（客户区从窗口最左一列开始，无系统边框）",
                              hex(at(ox + 1, oy + win_h / 2)) + " vs " + hex(kSidebar));
                        check(same(at(ox + win_w / 2, oy + 1), kTitleBar, 4),
                              "实拍：顶边中点就是我们画的标题栏（没有系统标题栏占位）",
                              hex(at(ox + win_w / 2, oy + 1)) + " vs " + hex(kTitleBar));
                        // 画布：取网格左边的留白（那里一定是画布色，不会被卡片/表格盖住）
                        check(same(at(ox + static_cast<int>(kSidebarW) + 8, oy + win_h / 2), kCanvas, 4),
                              "实拍：内容区左边留白是画布色",
                              hex(at(ox + static_cast<int>(kSidebarW) + 8, oy + win_h / 2)) + " vs " +
                                  hex(kCanvas));

                        // 切片 ③/④ 的像素证据：网格算出来的卡片、表格的表头与行**真的画在了那儿**。
                        // 采样点都取"空白处"（躲开文字），颜色不同才能证明各自画对了。
                        if (g_hero_rect.w > 0.0f) {
                            // 主卡右上角内侧：那里没有文字，应该是卡片白
                            const int hx = ox + static_cast<int>(g_hero_rect.x + g_hero_rect.w - 24.0f);
                            const int hy = oy + static_cast<int>(g_hero_rect.y + 24.0f);
                            check(same(at(hx, hy), kCard, 4),
                                  "实拍：网格主卡内部是卡片白（Bento 网格把卡摆到了算出来的位置）",
                                  hex(at(hx, hy)) + " vs " + hex(kCard));
                        }
                        if (g_table != nullptr) {
                            // 表格内部**不在实拍里采样**：屏幕实拍会被别的窗口盖住（这台机器上就
                            // 常有），中心那一片尤其容易 —— 界面内容的像素证据改由离屏 PNG +
                            // tools/dev/png_probe.py 断言（确定性，不受遮挡影响，两个平台都跑）。
                            // 实拍这里只留"窗口级"的几条：边框、圆角、侧栏、标题栏、画布、卡片。
                            const alg_rect table = alg_widget_get_bounds(g_table);
                            std::printf("[dashboard] 表格矩形 = %d,%d %dx%d（像素证据见 png_probe）\n",
                                        static_cast<int>(table.x), static_cast<int>(table.y),
                                        static_cast<int>(table.w), static_cast<int>(table.h));
                        }

                        const int corner_pref = dwm_corner_round();
                        if (corner_pref == 2) {          // DWMWCP_ROUND：系统支持圆角
                            const alg_color corner = at(ox + 1, oy + 1);
                            check(!same(corner, kSidebar, 6) && !same(corner, kTitleBar, 6),
                                  "实拍：窗口左上角既不是侧栏白也不是标题栏色 → **DWM 圆角生效**",
                                  hex(corner));
                        } else {
                            std::printf("[dashboard] 这台系统不支持 DWM 圆角（需要 Win11；当前 "
                                        "corner_preference=%d）—— 该项跳过\n", corner_pref);
                        }
                    }
                }
            }        // if (hwnd != nullptr)
        }            // if (window_test)
#endif

        // 5) Bento 网格 + 滚动列表（切片 ③）：这几条是"改尺寸不用重算坐标"的判据
        {
            const float gap = 12.0f;
            const float tiled = g_hero_rect.w + g_stat_b_rect.w + g_stat_c_rect.w + gap * 2.0f;
            check(std::fabs(tiled - g_grid_rect.w) < 0.01f,
                  "第一行三张卡（跨 5+3+4=12 列）正好铺满网格宽度（不留缝、不溢出）",
                  std::to_string(static_cast<int>(tiled)) + " vs " +
                      std::to_string(static_cast<int>(g_grid_rect.w)));
            check(g_hero_rect.x == g_grid_rect.x && g_hero_rect.y == g_grid_rect.y,
                  "主卡落在网格原点（位置是容器算的，不是手填的）");
            check(g_stat_b_rect.x == g_hero_rect.x + g_hero_rect.w + gap,
                  "第二张卡紧跟在主卡右边一个 gap 处（跨列数换了位置自动跟着换）",
                  std::to_string(static_cast<int>(g_stat_b_rect.x)));
            check(g_list_card_rect.y == g_hero_rect.y + g_hero_rect.h + gap,
                  "第 2 行的卡片在第 1 行下方一个 gap 处（行高由卡片自己声明）",
                  std::to_string(static_cast<int>(g_list_card_rect.y)));
            const float tiled2 = g_list_card_rect.w + g_url_card_rect.w + gap;
            check(std::fabs(tiled2 - g_grid_rect.w) < 0.01f &&
                      std::fabs(g_url_card_rect.x - (g_list_card_rect.x + g_list_card_rect.w + gap)) <
                          0.01f,
                  "第 2 行两张卡（跨 9+3=12 列）也正好铺满",
                  std::to_string(static_cast<int>(tiled2)) + " vs " +
                      std::to_string(static_cast<int>(g_grid_rect.w)) + "，右卡 x=" +
                      std::to_string(static_cast<int>(g_url_card_rect.x)));

            // 表格（列表视图）：滚轮 → 偏移 → 行真的跟着动的判据是"画出来的行位置变了"，
            // 这里用行模型自己的状态断言（行数、偏移、选中）—— 表格是**一个控件**，
            // 没有行控件可以被 get_bounds 探。
            const int32_t rows = algui_list_view_row_count(g_table);
            check(rows == 30, "表格里 30 行都加进去了（行不是控件：整张表就一个句柄）",
                  std::to_string(rows));
            const alg_rect table_rect = alg_widget_get_bounds(g_table);
            const float row_h = 34.0f;                      // dashboard 里设的 list-row-height
            const float header_h = 26.0f;                   // list-header-height
            const float view_h = table_rect.h - header_h;
            const float max_offset = static_cast<float>(rows) * row_h - view_h;
            check(max_offset > 0.0f, "内容比视口高（所以能滚）",
                  std::to_string(static_cast<int>(static_cast<float>(rows) * row_h)) + " vs " +
                      std::to_string(static_cast<int>(view_h)));

            const float cx = table_rect.x + 120.0f;
            const float cy = table_rect.y + table_rect.h * 0.5f;
            alg_window_inject_wheel(window, cx, cy, -1.0f);     // 往下滚一格
            check(algui_list_view_scroll(g_table) == row_h,
                  "滚轮下滚一格 → 偏移 = 行高 34（滚动步长来自样式属性）",
                  std::to_string(algui_list_view_scroll(g_table)));
            alg_window_inject_wheel(window, cx, cy, -100.0f);   // 滚过头
            check(algui_list_view_scroll(g_table) == max_offset,
                  "滚到底被夹住（偏移 = 内容高 - 视口高）",
                  std::to_string(algui_list_view_scroll(g_table)));
            alg_window_inject_wheel(window, cx, cy, 100.0f);
            check(algui_list_view_scroll(g_table) == 0.0f, "往回滚到底也夹住（不会变负）");

            // 点第 4 行 → 选中 + 状态行联动（表格该有的两条）
            algui_list_view_set_scroll(g_table, 0.0f);
            const float row4_y = table_rect.y + header_h + row_h * 3.0f + row_h * 0.5f;
            alg_window_inject_mouse(window, 1, cx, row4_y);
            alg_window_inject_mouse(window, 2, cx, row4_y);
            check(algui_list_view_selected(g_table) == 3, "点第 4 行 → 选中它（命中算的是行号）",
                  std::to_string(algui_list_view_selected(g_table)));
            const char* status = alg_widget_get_text(g_status_line);
            check(status != nullptr && std::strstr(status, "已选中第 4 行") != nullptr,
                  "选中行之后状态行跟着报（控件之间真的连上了）",
                  status != nullptr ? status : "(空)");
        }

        // 5b) 导航跟随 / 分段控件 / 主题 / 遮罩（切片 ④ 的验收）
        {
            // 导航：点第 4 项 → 胶囊与竖条挪过去、标题与状态行跟着换
            const alg_rect pill_before = alg_widget_get_bounds(g_nav_pill);
            alg_window_inject_mouse(window, 1, 60.0f, 78.0f + 40.0f * 3.0f + 17.0f);
            alg_window_inject_mouse(window, 2, 60.0f, 78.0f + 40.0f * 3.0f + 17.0f);
            const alg_rect pill_after = alg_widget_get_bounds(g_nav_pill);
            check(pill_after.y == pill_before.y + 40.0f * 3.0f && g_active_nav == 3,
                  "点第 4 项导航 → 选中胶囊挪过去（选中的位置跟着点击走）",
                  std::to_string(static_cast<int>(pill_after.y)));
            const char* nav_title = alg_widget_get_text(g_title_label);
            check(nav_title != nullptr && std::strstr(nav_title, "数据统计") != nullptr,
                  "标题跟着导航换（点了之后界面真的有反应）",
                  nav_title != nullptr ? nav_title : "(空)");

            // 分段控件：点"本月"→ 状态行跟着变
            const alg_rect seg_rect = alg_widget_get_bounds(g_segmented);
            const float seg_each = (seg_rect.w - 6.0f - 4.0f) / 3.0f;
            const float seg_x = seg_rect.x + 3.0f + 2.0f * (seg_each + 2.0f) + seg_each * 0.5f;
            alg_window_inject_mouse(window, 1, seg_x, seg_rect.y + seg_rect.h * 0.5f);
            alg_window_inject_mouse(window, 2, seg_x, seg_rect.y + seg_rect.h * 0.5f);
            check(algui_segmented_selected(g_segmented) == 2 &&
                      std::strstr(alg_widget_get_text(g_status_line), "本月") != nullptr,
                  "点分段控件第三段 → 选中 + 状态行报统计范围",
                  std::to_string(algui_segmented_selected(g_segmented)));

            // 主题：一个按钮换一整套色（按角色重刷整棵树，不重建界面）
            const alg_color light_canvas = alg_widget_style_color(
                alg_widget_child_at(root, 0), ALG_STYLE_BACKGROUND, alg_color{0, 0, 0, 0},
                ALG_STYLE_ANY_STATE);
            const alg_color light_card = alg_widget_style_color(
                alg_widget_parent(alg_widget_parent(g_table)), ALG_STYLE_BACKGROUND,
                alg_color{0, 0, 0, 0}, ALG_STYLE_ANY_STATE);
            switch_theme(root);
            const alg_color dark_canvas = alg_widget_style_color(
                alg_widget_child_at(root, 0), ALG_STYLE_BACKGROUND, alg_color{0, 0, 0, 0},
                ALG_STYLE_ANY_STATE);
            const alg_color dark_card = alg_widget_style_color(
                alg_widget_parent(alg_widget_parent(g_table)), ALG_STYLE_BACKGROUND,
                alg_color{0, 0, 0, 0}, ALG_STYLE_ANY_STATE);
            check(dark_canvas.r < light_canvas.r && dark_card.r < light_card.r,
                  "切到深色主题 → 画布与卡片底色都变深（按角色重刷，不重建界面）",
                  std::to_string(light_canvas.r) + "→" + std::to_string(dark_canvas.r));
            check(algui_list_view_row_count(g_table) == 30 &&
                      algui_list_view_selected(g_table) == 3,
                  "换主题不丢状态（表格的行与选中都还在）");
            // 深色主题也落一张 PNG：像素证据交给 png_probe（两个平台同一套断言）
            const int dark_rendered = alg_window_render_to_png(window, "algui_dashboard_dark.png", 0, 0);
            check(dark_rendered == 1, "深色主题离屏渲染成功", "algui_dashboard_dark.png");
            switch_theme(root);      // 换回浅色（截图给人眼看的是浅色）
            check(alg_widget_style_color(alg_widget_child_at(root, 0), ALG_STYLE_BACKGROUND,
                                         alg_color{0, 0, 0, 0}, ALG_STYLE_ANY_STATE)
                          .r ==
                      light_canvas.r,
                  "再切一次切回浅色（主题是两套可来回切的配色）");

            // 遮罩 + 转圈 + 提示：点"刷新数据"→ 遮罩亮起来 → 走 1.2 秒 → 自己收掉并弹提示
            const alg_rect refresh_rect{content_x + content_w - 210.0f, client.h - kStatusH + 6.0f,
                                        92.0f, 24.0f};
            check(algui_toast_count(g_toast_area) == 0, "刷新前没有提示",
                  std::to_string(algui_toast_count(g_toast_area)));
            alg_window_inject_mouse(window, 1, refresh_rect.x + 20.0f, refresh_rect.y + 12.0f);
            alg_window_inject_mouse(window, 2, refresh_rect.x + 20.0f, refresh_rect.y + 12.0f);
            // 遮罩的"可见"没法直接读：它盖在整窗上，用"点下面的控件不再有反应"来判（模态语义）
            const int32_t nav_before = g_active_nav;
            alg_window_inject_mouse(window, 1, 60.0f, 78.0f + 40.0f + 17.0f);
            alg_window_inject_mouse(window, 2, 60.0f, 78.0f + 40.0f + 17.0f);
            check(g_active_nav == nav_before, "遮罩亮着时点击被它吃掉（模态：下面的导航点不动）",
                  std::to_string(g_active_nav));
            for (int i = 0; i < 20; ++i) alg_window_inject_tick(window, 100.0f);   // 走 2 秒
            check(algui_toast_count(g_toast_area) == 1,
                  "倒计时走完 → 遮罩收掉并弹出成功提示（逐帧推进，不靠消息循环的特殊分支）",
                  std::to_string(algui_toast_count(g_toast_area)));
        }

        // 6) 离屏渲染 + 像素（离屏路径没有 DWM，圆角/投影只在窗口路径上验）
        const char* output = "algui_dashboard.png";
        const int rendered = alg_window_render_to_png(window, output, 0, 0);
        check(rendered == 1, "离屏渲染成功", output);

        // 6) 排版分级：探针在**绘制路径**上量过同一段文字（渲然后才有值）
        std::printf("[dashboard] 排版探针: 默认=%.1f, display 字族=%.1f, display+粗=%.1f\n",
                    static_cast<double>(g_probe_width[0]), static_cast<double>(g_probe_width[1]),
                    static_cast<double>(g_probe_width[2]));
        check(g_probe_width[0] > 0.0f, "排版探针量到了宽度（绘制路径通了）");
        check(g_probe_width[1] != g_probe_width[0],
              "换字体族后排版宽度真的变了（不是只写进属性）",
              std::to_string(g_probe_width[0]) + " → " + std::to_string(g_probe_width[1]));
        check(g_probe_width[2] > g_probe_width[0],
              "同一字族加粗到 700 后宽度变大（字重真的到了后端）",
              std::to_string(g_probe_width[0]) + " → " + std::to_string(g_probe_width[2]));

        if (window_test) std::printf("[dashboard] 窗口自检%s（失败 %d 项）\n",
                                     failures == 0 ? "通过 ✔" : "失败 ✘", failures);
        if (failures != 0) exit_code = 2;
    } else {
        alg_window_show(window);
        const int rc = alg_run(engine);
        std::printf("[dashboard] 消息循环结束 rc=%d（点击 %d 次）\n", rc, g_click_count);
        exit_code = rc;
    }

    alg_engine_destroy(engine);
    return exit_code;
}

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

// ---- 主题：切片 ① 先用一套浅色；等"主题令牌"那一步再把两套色都接上 ----
constexpr alg_color kCanvas   {244, 245, 247, 255};   // 画布 #F4F5F7
constexpr alg_color kSidebar  {255, 255, 255, 255};   // 侧栏 #FFFFFF
constexpr alg_color kTitleBar {248, 249, 251, 255};   // 标题栏
constexpr alg_color kLine     {228, 231, 236, 255};   // 发丝分隔线
constexpr alg_color kCard     {255, 255, 255, 255};   // 卡片
constexpr alg_color kAccent   {79, 70, 229, 255};     // 主色 indigo #4F46E5
constexpr alg_color kTextMain {23, 26, 33, 255};      // 主文字
constexpr alg_color kTextDim  {138, 147, 163, 255};   // 次要文字 #8A93A3
/// 自检定位色块：屏幕实拍靠它在整屏抓图里认出"窗口在哪" —— 屏幕上还有别人的窗口，
/// 而我们的窗口是 flip-model 表面（GDI 读不到内容），只能这样自己找自己
constexpr alg_color kMarker   {0, 255, 127, 255};

constexpr float kSidebarW  = 220.0f;
constexpr float kTitleH    = 44.0f;
constexpr float kStatusH   = 34.0f;
constexpr float kButtonW   = 36.0f;      // 标题栏每个窗口按钮的宽度

alg_widget* g_status_line = nullptr;
alg_widget* g_toast_line = nullptr;
alg_window* g_window = nullptr;      ///< 标题栏按钮要用它做窗口动作
int g_click_count = 0;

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

} // namespace

int main(int argc, char** argv) {
    const bool self_test = (argc > 1 && std::strcmp(argv[1], "--selftest") == 0);
    const bool window_test = (argc > 1 && std::strcmp(argv[1], "--window-selftest") == 0);

    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = "Microsoft YaHei UI";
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
    algui_extras_register(engine);               // 扩展控件（按钮/开关/滑块…）

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.title_utf8 = "AlGUI 控制台 · 作品监控";
    window_desc.width = 960;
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

    // ---------------------------------------------------------------- 侧栏 ----
    alg_widget* sidebar = add_panel(root, 0, 0, kSidebarW, client.h, kSidebar, 0.0f);
    (void)sidebar;
    add_panel(root, kSidebarW - 1, 0, 1, client.h, kLine, 0.0f);            // 发丝分隔线
    // 自检定位色块（客户区 (3,3) 起 6x6）：屏幕实拍时靠它在整屏里找到本窗口。
    // **只在自检时画** —— 正常跑的时候它就是个碍眼的绿点。
    if (self_test || window_test) add_panel(root, 3, 3, 6, 6, kMarker, 0.0f);

    // 品牌块：一个圆角方标 + 两行字
    add_panel(root, 16, 16, 34, 34, kAccent, 10.0f);
    add_label(root, 58, 14, 150, 20, "AlGUI 控制台", 14.0f, kTextMain);
    add_label(root, 58, 32, 150, 18, "作品监控 · 本地", 11.0f, kTextDim);

    // 导航项：选中项用一块淡色胶囊 + 左侧主色竖条
    const char* navs[] = {"作品监控", "作者管理", "下载任务", "数据统计", "系统设置"};
    const float nav_top = 78.0f;
    for (int i = 0; i < 5; ++i) {
        const float y = nav_top + static_cast<float>(i) * 40.0f;
        const bool active = (i == 0);
        if (active) {
            add_panel(root, 12, y, kSidebarW - 24, 34, alg_color{238, 238, 252, 255}, 9.0f);
            add_panel(root, 12, y + 8, 3, 18, kAccent, 1.5f);
        }
        add_label(root, 30, y + 7, 160, 20, navs[i], 13.0f,
                  active ? alg_color{67, 56, 202, 255} : kTextDim);
    }
    add_label(root, 16, client.h - 44, 190, 18, "● 正在监控 · 14 位作者", 12.0f,
              alg_color{22, 163, 74, 255});
    add_label(root, 16, client.h - 24, 190, 16, "v0.9 · AlGUI", 11.0f, kTextDim);

    // ------------------------------------------------------------ 标题栏 ----
    const float content_x = kSidebarW;
    const float content_w = client.w - kSidebarW;
    add_panel(root, content_x, 0, content_w, kTitleH, kTitleBar, 0.0f);
    add_panel(root, content_x, kTitleH - 1, content_w, 1, kLine, 0.0f);
    add_label(root, content_x + 24, 12, 320, 22, "作品监控", 15.0f, kTextMain);

    // 三个窗口按钮：最小化 / 最大化 / 关闭（图标字体留给切片 ②，先用文字符号）。
    // 注意它们**必须**真的接上窗口动作 —— 否则就是"看得见、点不动"的假按钮。
    const char* titles[] = {"—", "□", "✕"};
    alg_click_fn actions[] = {&on_minimize_click, &on_maximize_click, &on_close_click};
    const char* names[] = {"最小化", "最大化", "关闭"};
    for (int i = 0; i < 3; ++i) {
        const alg_rect rect{content_x + content_w - kButtonW * (3 - i) - 6, 8, kButtonW - 4, 28};
        alg_widget* button = alg_widget_create_ex(root, ALGUI_CLASS_ICON_BUTTON, &rect);
        alg_widget_set_text(button, titles[i]);
        alg_widget_set_font_size(button, 13.0f);
        algui_icon_button_set_bg(button, ALG_STATE_NORMAL, kTitleBar);
        algui_icon_button_set_bg(button, ALG_STATE_HOVER,
                                 i == 2 ? alg_color{220, 38, 38, 255} : alg_color{229, 231, 236, 255});
        // 前景色必须显式给：图标按钮默认是浅色文字（给深色底用的），在浅色标题栏上会"隐身"
        algui_icon_button_set_fg(button, ALG_STATE_NORMAL, kTextDim);
        algui_icon_button_set_fg(button, ALG_STATE_HOVER,
                                 i == 2 ? alg_color{255, 255, 255, 255} : kTextMain);
        algui_icon_button_set_radius(button, 6.0f);
        alg_widget_on_click(button, actions[i], const_cast<char*>(names[i]));
    }

    // 拖拽带：标题栏**除去**右侧三个按钮的那条带子（按钮必须还能点，所以要让开）
    alg_rect drag_band{content_x, 0, content_w - kButtonW * 3 - 12, kTitleH};
    alg_window_set_drag_band(window, &drag_band);
    alg_window_set_resize_border(window, 6);

    // ------------------------------------------------------ 内容区：两张卡 ----
    add_label(root, content_x + 24, kTitleH + 14, 300, 18, "实时跟踪 14 位作者的作品更新", 12.0f,
              kTextDim);
    add_panel(root, content_x + 24, kTitleH + 44, 300, 140, kCard, 14.0f);
    add_panel(root, content_x + 24 + 6, kTitleH + 50, 60, 22, alg_color{238, 238, 252, 255}, 11.0f);
    add_label(root, content_x + 36, kTitleH + 53, 60, 18, "实时监控", 11.0f,
              alg_color{67, 56, 202, 255});
    add_label(root, content_x + 40, kTitleH + 80, 120, 46, "14", 34.0f, kTextMain);
    add_label(root, content_x + 130, kTitleH + 106, 160, 20, "位作者正在跟踪", 12.0f, kTextDim);
    add_label(root, content_x + 40, kTitleH + 152, 260, 20, "今日已同步 128 条作品，3 个下载任务进行中",
              11.0f, kTextDim);

    add_panel(root, content_x + 344, kTitleH + 44, 250, 62, kCard, 14.0f);
    add_label(root, content_x + 364, kTitleH + 56, 200, 18, "今日新作品", 11.0f, kTextDim);
    add_label(root, content_x + 364, kTitleH + 74, 200, 26, "128", 22.0f, kTextMain);
    add_panel(root, content_x + 344, kTitleH + 122, 250, 62, kCard, 14.0f);
    add_label(root, content_x + 364, kTitleH + 134, 200, 18, "已下载", 11.0f, kTextDim);
    add_label(root, content_x + 364, kTitleH + 152, 200, 26, "1024", 22.0f, kTextMain);

    // ------------------------------------------------------------ 状态栏 ----
    add_panel(root, content_x, client.h - kStatusH, content_w, 1, kLine, 0.0f);
    g_status_line = add_label(root, content_x + 24, client.h - kStatusH + 9, 400, 18,
                              "已暂停 · 等待开始", 12.0f, kTextMain);
    g_window = window;   // 标题栏按钮要在回调里用它
    g_toast_line = add_label(root, content_x + content_w - 220, client.h - kStatusH + 9, 200, 18,
                             "拖动标题栏可移动窗口", 11.0f, kTextDim);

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
        check(static_cast<int>(client.w) == 960 && static_cast<int>(client.h) == 620,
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
                        check(same(at(ox + win_w / 2, oy + win_h / 2), kCanvas, 4),
                              "实拍：窗口中心是画布色", hex(at(ox + win_w / 2, oy + win_h / 2)) +
                              " vs " + hex(kCanvas));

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

        // 5) 离屏渲染 + 像素（离屏路径没有 DWM，圆角/投影只在窗口路径上验）
        const char* output = "algui_dashboard.png";
        const int rendered = alg_window_render_to_png(window, output, 0, 0);
        check(rendered == 1, "离屏渲染成功", output);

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

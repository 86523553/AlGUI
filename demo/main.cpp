// ============================================================================
//  AlGUI demo / 无头自检
//
//  正常跑： algui_demo.exe            → 显示窗口，鼠标点按钮、Tab 切焦点、空格激活
//  自检跑： algui_demo.exe --selftest → 注入鼠标/按键把各个按钮摆成不同状态，
//                                      离屏渲染成 PNG，退出码 0 表示通过
//
//  自检覆盖的链路：ABI → 控件树 → 命中测试 → 状态裁决 → 主题调色板 → 渐变/圆角/边框
//                  → UTF-8 文本 → DWrite/Pango 排版 → D2D/Cairo 绘制 → 回读 → PNG
// ============================================================================
#include <algui/algui.h>

#include <cstdio>
#include <cstring>

// 各平台默认字体由 CMake 注入（Windows: Microsoft YaHei UI / Linux: Noto Sans CJK SC）
#ifndef ALGUI_DEMO_FONT_UTF8
#  define ALGUI_DEMO_FONT_UTF8 "Microsoft YaHei UI"
#endif

namespace {

int         g_clicks = 0;
alg_widget* g_status = nullptr;

void ALG_CALL on_click(alg_widget* widget, void* /*user*/) {
    ++g_clicks;
    char buffer[192];
    const int checked = alg_button_is_checked(widget);
    std::snprintf(buffer, sizeof(buffer),
                  "已激活 %d 次（控件类型=%d，选中=%d）—— set_text 全程走 UTF-8 ABI",
                  g_clicks, alg_widget_kind_of(widget), checked);
    alg_widget_set_text(g_status, buffer);
}

/// 加一个按钮并返回句柄
alg_widget* add_button(alg_widget* root, float x, float y, float w, float h, const char* text) {
    const alg_rect rect{x, y, w, h};
    return alg_button_create(root, &rect, text);
}

} // namespace

int main(int argc, char** argv) {
    const bool self_test = (argc > 1 && std::strcmp(argv[1], "--selftest") == 0);

    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = ALGUI_DEMO_FONT_UTF8;
    engine_desc.default_font_size = 15.0f;

    alg_engine* engine = alg_engine_create(&engine_desc);
    if (engine == nullptr) {
        std::printf("[AlGUI] 引擎创建失败: %s\n", alg_last_error(nullptr));
        return 1;
    }

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.title_utf8 = "AlGUI v0.2 — 按钮状态 / 几何 / 渐变 / 焦点键盘";
    window_desc.width = 880;
    window_desc.height = 430;

    alg_window* window = alg_window_create(engine, &window_desc);
    if (window == nullptr) {
        std::printf("[AlGUI] 窗口创建失败: %s\n", alg_last_error(engine));
        alg_engine_destroy(engine);
        return 1;
    }

    alg_widget* root = alg_window_root(window);
    if (root == nullptr) {
        std::printf("[AlGUI] 取根容器失败\n");
        alg_engine_destroy(engine);
        return 1;
    }

    const float bw = 168.0f;
    const float bh = 44.0f;

    // ---- 标题 + emoji（顺带验证 UTF-8 → UTF-16 边界与彩色 emoji） ----
    const alg_rect title_rect{28.0f, 18.0f, 824.0f, 26.0f};
    alg_widget* title = alg_label_create(root, &title_rect,
                                         "AlGUI v0.2 — 按钮：状态调色板 / 圆角 / 边框 / 渐变 / 选中态 / 焦点键盘");
    alg_widget_set_font_size(title, 15.5f);

    const alg_rect emoji_rect{28.0f, 48.0f, 824.0f, 24.0f};
    alg_widget* emoji = alg_label_create(root, &emoji_rect, "中文与 emoji 混排：😀 🚀 ✨ 🧩 —— 非 BMP 码点走代理对");
    alg_widget_set_font_size(emoji, 13.5f);
    alg_widget_set_text_color(emoji, alg_color{190, 196, 208, 255});

    // ---- 状态画廊：每个按钮摆成一种状态 ----
    alg_widget* b_normal   = add_button(root, 28.0f,  92.0f, bw, bh, "正常");
    alg_widget* b_hover    = add_button(root, 210.0f, 92.0f, bw, bh, "悬停");
    alg_widget* b_pressed  = add_button(root, 392.0f, 92.0f, bw, bh, "按下");
    alg_widget* b_checked  = add_button(root, 574.0f, 92.0f, bw, bh, "选中");

    alg_widget* b_disabled = add_button(root, 28.0f,  148.0f, bw, bh, "禁用");
    alg_widget* b_gradient = add_button(root, 210.0f, 148.0f, bw, bh, "渐变背景");
    alg_widget* b_rounded  = add_button(root, 392.0f, 148.0f, bw, bh, "大圆角 + 边框");
    alg_widget* b_keyboard = add_button(root, 574.0f, 148.0f, bw, bh, "键盘聚焦");

    // 选中态：checkable + checked（对应 ExDUIR 的 CHECKBUTTON / XCGUI 的 bCheck）
    alg_button_set_checkable(b_checked, 1);
    alg_button_set_checked(b_checked, 1);

    // 禁用态
    alg_widget_set_enabled(b_disabled, 0);

    // 渐变背景（竖直），对应 ExDUIR 的 CRBKGBEGIN/CRBKGBEGIN 线性渐变
    {
        alg_button_theme theme;
        alg_button_get_default_theme(&theme);
        theme.bg_gradient_begin = alg_color{70, 132, 214, 255};
        theme.bg_gradient_end   = alg_color{36, 62, 120, 255};
        theme.gradient_axis     = 0;
        theme.radius            = 10.0f;
        alg_button_set_theme(b_gradient, &theme);
    }

    // 大圆角 + 边框 + 水平渐变
    {
        alg_button_theme theme;
        alg_button_get_default_theme(&theme);
        theme.radius = 18.0f;
        theme.border_width = 2.0f;
        theme.border[ALG_STATE_NORMAL] = alg_color{120, 170, 240, 255};
        theme.border[ALG_STATE_HOVER]  = alg_color{160, 200, 255, 255};
        theme.bg_gradient_begin = alg_color{58, 88, 150, 255};
        theme.bg_gradient_end   = alg_color{96, 150, 220, 255};
        theme.gradient_axis     = 1;
        alg_button_set_theme(b_rounded, &theme);
    }

    // 点击回调挂到所有按钮上（含键盘激活路径）
    alg_widget* all_buttons[] = {b_normal, b_hover, b_pressed, b_checked,
                                 b_disabled, b_gradient, b_rounded, b_keyboard};
    for (alg_widget* b : all_buttons) {
        alg_widget_on_click(b, &on_click, nullptr);
    }

    const alg_rect status_rect{28.0f, 206.0f, 824.0f, 26.0f};
    g_status = alg_label_create(root, &status_rect, "尚未点击");
    alg_widget_set_text_color(g_status, alg_color{150, 214, 170, 255});

    const alg_rect hint_rect{28.0f, 244.0f, 824.0f, 160.0f};
    alg_widget* hint = alg_label_create(root, &hint_rect,
        "自检时被注入状态：悬停=鼠标移入 / 按下=鼠标按下未抬起 / 选中=set_checked / 禁用=set_enabled(0) / 键盘聚焦=Tab 焦点环 + 空格激活\n"
        "对照实现：ExDUIR 的 BUTTONEX_PROP_CRBKG*/CRBORDER*/RADIUS/STROKEWIDTH/渐变 与 FOCUSABLE|TABSTOP；\n"
        "XCGUI 的 XBtn_SetCheck / EnableCursorHand / SetOffset / SetFocus-KillFocus 事件。\n"
        "尚未做（需要图像层）：状态图片、九宫格拉伸、图标、多帧动画、Tooltip、主题包与 JSON/CSS 声明式层。");
    alg_widget_set_font_size(hint, 13.0f);
    alg_widget_set_text_wrap(hint, 1);
    alg_widget_set_text_color(hint, alg_color{128, 134, 148, 255});

    int exit_code = 0;
    if (self_test) {
        // 1) 悬停：鼠标移入"悬停"按钮
        alg_window_inject_mouse(window, 0, 210.0f + bw * 0.5f, 92.0f + bh * 0.5f);
        // 2) 按下：在"按下"按钮上按下但不抬起（悬停仍留在上一个按钮）
        alg_window_inject_mouse(window, 1, 392.0f + bw * 0.5f, 92.0f + bh * 0.5f);
        // 3) 键位聚焦 + 空格激活（同时验证焦点环与键盘激活）
        alg_widget_set_focus(b_keyboard);
        alg_window_inject_key(window, ALG_KEY_SPACE, 0);
        const int clicks_after_space = g_clicks;

        // 4) Tab 导航：可聚焦控件应依次轮转
        alg_widget* before_tab = alg_window_focused_widget(window);
        alg_window_inject_key(window, ALG_KEY_TAB, 0);
        alg_widget* after_tab = alg_window_focused_widget(window);
        alg_window_inject_key(window, ALG_KEY_TAB, 1);          // Shift+Tab 回退
        alg_widget* after_shift_tab = alg_window_focused_widget(window);

        std::printf("[AlGUI] 自检: 空格激活次数=%d, Tab %s -> %s, Shift+Tab 回到 %s\n",
                    clicks_after_space,
                    before_tab == after_tab ? "未移动(异常)" : "已移动",
                    after_tab == after_shift_tab ? "未回退(异常)" : "已回退",
                    after_shift_tab == before_tab ? "原控件" : "其他控件");

        // 复位到键盘聚焦按钮，让截图里的焦点环落在预期的控件上
        alg_widget_set_focus(b_keyboard);

        const char* output = "algui_selftest.png";
        const int ok = alg_window_render_to_png(window, output, 0, 0);
        std::printf("[AlGUI] 自检: 点击次数=%d, 离屏渲染%s -> %s\n", g_clicks, ok ? "成功" : "失败", output);

        const bool tab_ok = (before_tab != after_tab) && (after_shift_tab == before_tab);
        if (!ok || g_clicks < 1 || !tab_ok) exit_code = 2;
    } else {
        alg_window_show(window);
        const int rc = alg_run(engine);
        std::printf("[AlGUI] 消息循环结束, rc=%d, 点击次数=%d\n", rc, g_clicks);
        exit_code = rc;
    }

    alg_engine_destroy(engine);
    return exit_code;
}

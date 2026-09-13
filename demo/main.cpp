// ============================================================================
//  AlGUI demo / 无头自检
//
//  正常跑： algui_demo.exe            → 显示窗口，鼠标点按钮
//  自检跑： algui_demo.exe --selftest → 注入一次点击、离屏渲染成 PNG、退出
//          （不弹窗、不依赖人操作，便于 CI 与"看图验收"）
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

void ALG_CALL on_click(alg_widget* /*button*/, void* /*user*/) {
    ++g_clicks;
    char buffer[192];
    std::snprintf(buffer, sizeof(buffer), "已点击 %d 次 —— set_text 全程走 UTF-8 ABI", g_clicks);
    alg_widget_set_text(g_status, buffer);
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
    window_desc.title_utf8 = "AlGUI v0.1 — 初始化 / 标签 / 按钮";
    window_desc.width = 720;
    window_desc.height = 400;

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

    // ---- 标签：纯自绘文本，UTF-8 进、D2D 边界转 UTF-16 ----
    const alg_rect title_rect{28.0f, 24.0f, 664.0f, 30.0f};
    alg_widget* title = alg_label_create(root, &title_rect,
                                         "AlGUI v0.1 — 内核 UTF-8 / 后端 D2D1.1 + DirectWrite / 公共 ABI 纯 C");
    alg_widget_set_font_size(title, 16.0f);
    alg_widget_set_text_color(title, alg_color{236, 238, 243, 255});

    const alg_rect emoji_rect{28.0f, 62.0f, 664.0f, 30.0f};
    alg_widget* emoji = alg_label_create(root, &emoji_rect,
                                         "彩色 emoji 与中文混排（U+1F600 走代理对）：😀 🚀 ✨ 🧩 中文");
    alg_widget_set_font_size(emoji, 15.0f);
    alg_widget_set_text_color(emoji, alg_color{190, 196, 208, 255});

    // ---- 按钮：正常 / hover / pressed / 禁用 四种状态 ----
    const alg_rect button_rect{28.0f, 118.0f, 180.0f, 44.0f};
    alg_widget* button = alg_button_create(root, &button_rect, "点我一下");
    alg_widget_on_click(button, &on_click, nullptr);

    const alg_rect disabled_rect{228.0f, 118.0f, 180.0f, 44.0f};
    alg_widget* disabled = alg_button_create(root, &disabled_rect, "禁用状态");
    alg_widget_set_enabled(disabled, 0);

    const alg_rect status_rect{28.0f, 186.0f, 664.0f, 28.0f};
    g_status = alg_label_create(root, &status_rect, "尚未点击");
    alg_widget_set_text_color(g_status, alg_color{150, 214, 170, 255});

    const alg_rect hint_rect{28.0f, 240.0f, 664.0f, 120.0f};
    alg_widget* hint = alg_label_create(root, &hint_rect,
                                        "本版验证链路：alg_engine_create → 窗口/消息泵 → 控件树 → 绘制（D2D1.1）→ UTF-8 文本（DWrite）→ 点击回调\n"
                                        "后端抽象：core 不认识 HWND/D2D；以后的 Skia+X11 后端只需实现同一组纯虚接口");
    alg_widget_set_font_size(hint, 13.5f);
    alg_widget_set_text_wrap(hint, 1);
    alg_widget_set_text_color(hint, alg_color{128, 134, 148, 255});

    int exit_code = 0;
    if (self_test) {
        // 注入一次点击：鼠标移到按钮中心 → 按下 → 抬起
        const float cx = button_rect.x + button_rect.w * 0.5f;
        const float cy = button_rect.y + button_rect.h * 0.5f;
        alg_window_inject_mouse(window, 0, cx, cy);   // move
        alg_window_inject_mouse(window, 1, cx, cy);   // down
        alg_window_inject_mouse(window, 2, cx, cy);   // up

        const char* output = "algui_selftest.png";
        const int ok = alg_window_render_to_png(window, output, 0, 0);
        std::printf("[AlGUI] 自检: 点击次数=%d, 离屏渲染%s -> %s\n", g_clicks, ok ? "成功" : "失败", output);
        if (!ok || g_clicks != 1) exit_code = 2;
    } else {
        alg_window_show(window);
        const int rc = alg_run(engine);
        std::printf("[AlGUI] 消息循环结束, rc=%d, 点击次数=%d\n", rc, g_clicks);
        exit_code = rc;
    }

    alg_engine_destroy(engine);
    return exit_code;
}

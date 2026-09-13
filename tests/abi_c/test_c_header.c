/* ============================================================================
 * 编译期断言：algui.h 必须能被**纯 C** 编译器直接接受。
 *
 * 这个文件是 .c，由 CMake 用 C 编译器编译（见 CMakeLists 的 algui_abi_c_check）。
 * 一旦有人往公共头里塞了 windows.h / d2d1.h / class / std:: 之类的东西，
 * 这里就会编译失败 —— 比写在文档里靠人自觉可靠。
 * ==========================================================================*/
#include <algui/algui.h>

#include <stddef.h>

/* 用一遍公开类型与函数指针类型，确保它们在 C 里是完整、可用的 */
static const alg_click_fn  g_click = NULL;
static const alg_size      g_size = {0.0f, 0.0f};
static const alg_color     g_color = {0, 0, 0, 255};
static const alg_widget_kind g_kind = ALG_WIDGET_BUTTON;

int algui_c_abi_header_is_c_compatible(void);

int algui_c_abi_header_is_c_compatible(void) {
    alg_engine_desc engine_desc;
    alg_window_desc window_desc;
    alg_rect        rect;

    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = "Microsoft YaHei UI";
    engine_desc.default_font_size = 14.0f;

    window_desc.struct_size = sizeof(window_desc);
    window_desc.title_utf8 = "AlGUI";
    window_desc.width = 800;
    window_desc.height = 600;
    window_desc.flags = ALG_WINDOW_RESIZABLE;

    rect.x = 0.0f; rect.y = 0.0f; rect.w = 10.0f; rect.h = 10.0f;

    return (int)(g_size.w + g_color.a + (int)g_kind + (g_click == NULL) + rect.w) +
           (int)engine_desc.struct_size + (int)window_desc.struct_size;
}

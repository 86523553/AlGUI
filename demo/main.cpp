// ============================================================================
//  AlGUI demo / 无头自检
//
//  两条路径都在这个文件里演示：
//    A) 内置控件：button 的状态调色板 / 渐变 / 圆角边框 / 选中 / 焦点键盘
//    B) **自定义控件：涟漪按钮 —— 只用公共 ABI 实现，不改内核**
//       （对应 易语言 里的 Md按钮2_Ex：点击点 + 定时器 + 缓动 + 圆形波纹）
//
//  正常跑： algui_demo.exe            → 显示窗口，可以点、可以 Tab/空格
//  自检跑： algui_demo.exe --selftest → 注入鼠标/按键/帧，离屏渲染 PNG，退出码 0 = 通过
// ============================================================================
#include <algui/algui.h>
#include <algui/algui.hpp>          // C++ 链式封装（纯 header，可只用 C ABI 而不用它）
#include <algui/algui_extras.h>     // 扩展控件（图标按钮 / 状态图片按钮），同样只用公共 ABI
#include <algui/algui_extras.hpp>   // 扩展控件的 C++ 链式封装（可选，header-only）
#if defined(ALGUI_DEMO_HAS_DECL)
#  include "decl/document.h"       // 声明式层：JSON 结构 + CSS 式样式（ALGUI_BUILD_DECL=OFF 时没有它）
#endif

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

// 各平台默认字体由 CMake 注入（Windows: Microsoft YaHei UI / Linux: Noto Sans CJK SC）
#ifndef ALGUI_DEMO_FONT_UTF8
#  define ALGUI_DEMO_FONT_UTF8 "Microsoft YaHei UI"
#endif

// Windows：自带崩溃处理器 —— 打印带符号的调用栈，并且**不弹系统错误框**
// （弹窗会打断使用者，而且对定位问题没有帮助；有 PDB 时能看到函数名）
#if defined(_WIN32)
#  include <windows.h>
#  include <dbghelp.h>
#  pragma comment(lib, "dbghelp.lib")

namespace {

LONG CALLBACK crash_handler(EXCEPTION_POINTERS* ep) {
    const auto* rec = ep->ExceptionRecord;
    const HMODULE module = ::GetModuleHandleW(nullptr);
    std::fprintf(stderr, "\n[崩溃] code=0x%08lX 指令地址=%p",
                 static_cast<unsigned long>(rec->ExceptionCode), rec->ExceptionAddress);
    if (rec->NumberParameters >= 2) {
        std::fprintf(stderr, " 访问地址=%p", reinterpret_cast<void*>(rec->ExceptionInformation[1]));
    }
    std::fprintf(stderr, "\n[崩溃] 模块内偏移=+0x%llX\n",
                 static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(rec->ExceptionAddress) -
                                                 reinterpret_cast<uintptr_t>(module)));

    HANDLE process = ::GetCurrentProcess();
    ::SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    ::SymInitialize(process, nullptr, TRUE);

    alignas(SYMBOL_INFO) char storage[sizeof(SYMBOL_INFO) + 512] = {};
    auto* sym = reinterpret_cast<SYMBOL_INFO*>(storage);
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    sym->MaxNameLen = 511;

    DWORD64 displacement = 0;
    if (::SymFromAddr(process, reinterpret_cast<DWORD64>(rec->ExceptionAddress), &displacement, sym)) {
        std::fprintf(stderr, "[崩溃] 出错位置: %s + 0x%llX\n", sym->Name,
                     static_cast<unsigned long long>(displacement));
    }

    void* frames[32] = {};
    const USHORT count = ::CaptureStackBackTrace(0, 32, frames, nullptr);
    for (USHORT i = 0; i < count; ++i) {
        displacement = 0;
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 511;
        if (::SymFromAddr(process, reinterpret_cast<DWORD64>(frames[i]), &displacement, sym)) {
            std::fprintf(stderr, "[崩溃]   #%02u %s + 0x%llX\n", i, sym->Name,
                         static_cast<unsigned long long>(displacement));
        } else {
            std::fprintf(stderr, "[崩溃]   #%02u <未知> %p\n", i, frames[i]);
        }
    }
    std::fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;      // 继续走默认处理（退出码非 0）
}

void install_crash_handler() {
    ::SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);   // 不要弹系统错误框
    ::AddVectoredExceptionHandler(1, crash_handler);
}

} // namespace
#else
namespace {
void install_crash_handler() {}
} // namespace
#endif

namespace {

int         g_builtin_clicks = 0;
alg_widget* g_status = nullptr;
alg_widget* g_backend_label = nullptr;
alg_widget* g_progress = nullptr;      ///< 滑块拖动时由回调驱动（新控件那一排的进度条）
char        g_status_buffer[256] = {0};
char        g_backend_buffer[256] = {0};

void ALG_CALL on_slider_changed(alg_widget* /*widget*/, float value, void* /*user*/) {
    // 滑块 → 进度条：值回调只在**真的变了**时来，所以这里不用自己去重
    if (g_progress != nullptr) algui_progress_bar_set_progress(g_progress, value / 100.0f);
}

void ALG_CALL on_click(alg_widget* widget, void* /*user*/) {
    ++g_builtin_clicks;
    std::snprintf(g_status_buffer, sizeof(g_status_buffer),
                  "内置按钮激活 %d 次（类型=%d，选中=%d）—— set_text 全程走 UTF-8 ABI",
                  g_builtin_clicks, alg_widget_kind_of(widget), alg_button_is_checked(widget));
    alg_widget_set_text(g_status, g_status_buffer);
}

alg_widget* add_button(alg_widget* root, float x, float y, float w, float h, const char* text) {
    const alg_rect rect{x, y, w, h};
    return alg_button_create(root, &rect, text);
}

/// 取素材：cwd、上级目录、以及**编译期编进去的工程根目录**都试一遍，并打印实际生效的路径。
/// 为什么要把工程根目录也编进去：demo 从别的目录启动时素材会静默找不到，
/// 图像按钮就画成空白 —— 这种"看起来像渲染 bug"的假象排查代价太高（真踩过一次）。
/// 找不到就返回 nullptr 并让自检失败，素材缺失必须显形，不能悄悄跳过。
alg_image* load_asset(alg_engine* engine, const char* relative_path) {
#ifndef ALGUI_DEMO_ROOT_UTF8
#  define ALGUI_DEMO_ROOT_UTF8 ""
#endif
    const char* prefixes[] = {"", "../", "../../", ALGUI_DEMO_ROOT_UTF8};
    for (const char* prefix : prefixes) {
        char path[512];
        std::snprintf(path, sizeof(path), "%s%s", prefix, relative_path);
        if (alg_image* image = alg_image_load(engine, path)) {
            std::printf("[AlGUI] 素材: %s（%s）\n", path, relative_path);
            return image;
        }
    }
    std::printf("[AlGUI] 素材缺失: %s（%s）—— 先跑 python tools/dev/make_assets.py\n",
                relative_path, alg_last_error(nullptr));
    return nullptr;
}

// ===========================================================================
//  B) 自定义控件：涟漪按钮（本文件内实现，一个字都不改库）
// ===========================================================================
struct RippleButtonState {
    float     x;                 // 涟漪起点（控件内局部坐标）
    float     y;
    float     progress;          // 0..1
    int       active;
    int       activations;
    alg_color bg;
    alg_color bg_pressed;
    alg_color ripple;
    alg_color text_color;
    float     radius;
    float     duration_ms;
    char      label[64];
};

/// 到四角的最远距离 —— 保证涟漪能铺满整个控件
float farthest_corner(float x, float y, float w, float h) {
    const float d0 = std::sqrt(x * x + y * y);
    const float d1 = std::sqrt((w - x) * (w - x) + y * y);
    const float d2 = std::sqrt(x * x + (h - y) * (h - y));
    const float d3 = std::sqrt((w - x) * (w - x) + (h - y) * (h - y));
    float m = d0;
    if (d1 > m) m = d1;
    if (d2 > m) m = d2;
    if (d3 > m) m = d3;
    return m;
}

/// 控件过程：ExDUIR 的 ClsPROC 在这里等价物
int32_t ALG_CALL ripple_proc(alg_widget* self, int32_t event,
                             const alg_widget_event_info* info, void* /*user*/) {
    auto* st = static_cast<RippleButtonState*>(alg_widget_user_data(self));
    if (st == nullptr) return 0;

    switch (event) {
        // 实例初始化：user_data 是零初始化原始内存，默认成员初始化器不会执行，
        // 所以自己的状态必须在这里显式初始化（对应 ExDUIR 的 WM_CREATE / 易语言的 #事件_创建）
        case ALG_WE_INIT:
            st->x = 0.0f;
            st->y = 0.0f;
            st->progress = 0.0f;
            st->active = 0;
            st->activations = 0;
            st->bg = alg_color{40, 44, 52, 255};
            st->bg_pressed = alg_color{56, 62, 74, 255};
            st->ripple = alg_color{255, 255, 255, 150};
            st->text_color = alg_color{236, 240, 248, 255};
            st->radius = 10.0f;
            st->duration_ms = 380.0f;
            std::snprintf(st->label, sizeof(st->label), "点我（自定义）");
            return 1;

        case ALG_WE_POINTER_DOWN:
            // 与 易语言 版一致：取点击点 + 启动动画（这里用库的帧调度，不自己 SetTimer）
            st->x = info->x;
            st->y = info->y;
            st->progress = 0.0f;
            st->active = 1;
            alg_widget_request_frame(self, 16.0f);
            return 1;

        case ALG_WE_TICK: {
            if (!st->active) return 0;
            // 动画时长也可以由样式给（#ripple { ripple-duration: 600ms }）：
            // 效果参数不该焊死在控件里，这正是"涟漪不应该是按钮内置"那条意见的落点
            const float duration = alg_widget_style_number(self, "ripple-duration",
                                                          st->duration_ms, ALG_STYLE_ANY_STATE);
            st->progress += info->delta / (duration > 1.0f ? duration : 1.0f);
            if (st->progress >= 1.0f) {
                st->progress = 0.0f;
                st->active = 0;
                return 0;                      // 动画结束，不再要帧
            }
            return 1;                          // 还要下一帧
        }

        case ALG_WE_KEY_DOWN:
            if (info->key == ALG_KEY_SPACE || info->key == ALG_KEY_ENTER) {
                ++st->activations;
                std::snprintf(g_status_buffer, sizeof(g_status_buffer),
                              "自定义控件被键盘激活 %d 次", st->activations);
                alg_widget_set_text(g_status, g_status_buffer);
                return 1;                      // 已处理，不让默认逻辑再走一遍
            }
            return 0;

        case ALG_WE_ACTIVATE:
            ++st->activations;
            std::snprintf(g_status_buffer, sizeof(g_status_buffer),
                          "自定义控件被激活 %d 次（同一个 alg_widget_* API 体系）", st->activations);
            alg_widget_set_text(g_status, g_status_buffer);
            return 1;

        case ALG_WE_PAINT: {
            alg_canvas* canvas = info->canvas;
            if (canvas == nullptr) return 0;

            // 画布坐标 = 窗口坐标：控件用 alg_widget_get_bounds 拿自己的矩形
            const alg_rect b = alg_widget_get_bounds(self);
            const alg_rect body{b.x, b.y, b.w, b.h};

            // 外观全部走命名样式属性，user_data 里的值只当"没写样式时的缺省"。
            // 于是同一份 demo 代码既能在无样式下自绘，也能被样式表接管外观。
            const int32_t slot = alg_widget_get_state(self);
            const alg_color bg_normal =
                alg_widget_style_color(self, ALG_STYLE_BACKGROUND, st->bg, slot);
            const alg_color bg_pressed =
                alg_widget_style_color(self, ALG_STYLE_BACKGROUND, st->bg_pressed,
                                       ALG_STATE_PRESSED);
            const alg_color text_color =
                alg_widget_style_color(self, ALG_STYLE_TEXT_COLOR, st->text_color, slot);
            const alg_color ripple_color =
                alg_widget_style_color(self, "ripple-color", st->ripple, ALG_STYLE_ANY_STATE);
            const float radius =
                alg_widget_style_number(self, ALG_STYLE_BORDER_RADIUS, st->radius,
                                        ALG_STYLE_ANY_STATE);

            alg_canvas_fill_round_rect(canvas, &body, radius,
                                       st->active ? bg_pressed : bg_normal);

            if (st->active) {
                // 尺寸 out_cubic（扩张快收尾缓） + 淡出 in_cubic —— 与 易语言 版同一套思路。
                // 区别一：那边预渲染 PNG 圆再贴图，这里直接矢量画（无图片素材、任意 DPI 清晰）
                // 区别二：这里用**径向渐变**做软边，硬边圆盘看起来会"廉价"
                const float t_size = alg_easing_out_cubic(st->progress);
                const float t_fade = alg_easing_in_cubic(st->progress);

                const float alpha = static_cast<float>(ripple_color.a) * (1.0f - t_fade);
                if (alpha >= 1.0f) {
                    alg_color inner = ripple_color;
                    inner.a = static_cast<uint8_t>(alpha > 255.0f ? 255.0f : alpha);
                    alg_color outer = inner;
                    outer.a = 0;                       // 外圈透明 → 软边

                    const float max_r = farthest_corner(st->x, st->y, b.w, b.h);
                    const float r = max_r * t_size;
                    const alg_rect circle{b.x + st->x - r, b.y + st->y - r, r * 2.0f, r * 2.0f};

                    // 必须裁剪：否则涟漪会画到控件外面
                    alg_canvas_push_clip_round_rect(canvas, &body, radius);
                    alg_canvas_fill_ellipse_gradient(canvas, &circle, inner, outer);
                    alg_canvas_pop_clip(canvas);
                }
            }

            alg_canvas_stroke_round_rect(canvas, &body, radius,
                                        alg_color{120, 170, 240, 160}, 1.0f);
            // 文本优先用控件自己的（alg_widget_set_text / JSON 里的 text），
            // user_data 里那个 label 只当缺省 —— 否则"文档里写了 text 却不显示"，
            // 这种静默不一致最费时间
            const char* widget_text = alg_widget_get_text(self);
            const char* label = (widget_text != nullptr && widget_text[0] != '\0')
                                    ? widget_text
                                    : st->label;
            alg_canvas_draw_text(canvas, self, label, &body, text_color,
                                 ALG_ALIGN_CENTER, ALG_VALIGN_MIDDLE);
            return 1;
        }

        default:
            return 0;
    }
}

// ===========================================================================
//  窗口路径验证：抓窗口客户区像素
//
//  教训：之前只验证了"离屏渲染 → PNG"，而 present()（把画面推到窗口）这条路
//  一次都没测过 —— 结果扫描行间距写错，窗口里全是横向条纹。抓一次窗口像素就能发现。
// ===========================================================================
struct WindowCapture {
    int                  width = 0;
    int                  height = 0;
    std::vector<uint8_t> bgra;      // 自上而下，每像素 BGRA

    bool valid() const { return width > 0 && height > 0 && !bgra.empty(); }
    alg_color at(int x, int y) const {
        const size_t i = (static_cast<size_t>(y) * static_cast<size_t>(width) +
                          static_cast<size_t>(x)) * 4u;
        return alg_color{bgra[i + 2], bgra[i + 1], bgra[i + 0], bgra[i + 3]};
    }
};

#if defined(_WIN32)
WindowCapture capture_window(void* hwnd_ptr) {
    WindowCapture cap;
    if (hwnd_ptr == nullptr) return cap;
    HWND hwnd = static_cast<HWND>(hwnd_ptr);

    RECT rc{};
    if (!::GetClientRect(hwnd, &rc)) return cap;
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    if (w <= 0 || h <= 0) return cap;

    HDC window_dc = ::GetDC(hwnd);
    if (window_dc == nullptr) return cap;
    HDC mem_dc = ::CreateCompatibleDC(window_dc);
    HBITMAP bitmap = ::CreateCompatibleBitmap(window_dc, w, h);
    HGDIOBJ old_bitmap = ::SelectObject(mem_dc, bitmap);

    ::BitBlt(mem_dc, 0, 0, w, h, window_dc, 0, 0, SRCCOPY);   // 把窗口内容拷进内存位图

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;                              // 自上而下
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    cap.bgra.assign(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u, 0);
    const int lines = ::GetDIBits(mem_dc, bitmap, 0, static_cast<UINT>(h),
                                 cap.bgra.data(), &bmi, DIB_RGB_COLORS);

    ::SelectObject(mem_dc, old_bitmap);
    ::DeleteObject(bitmap);
    ::DeleteDC(mem_dc);
    ::ReleaseDC(hwnd, window_dc);

    if (lines == 0) {
        cap.bgra.clear();
        return cap;
    }
    cap.width = w;
    cap.height = h;
    return cap;
}
#else
WindowCapture capture_window(void*) { return WindowCapture{}; }   // 其他平台走 XWD 外部校验
#endif

/// 通道差是否在容差内（文字抗锯齿在窗口/离屏两种目标上不同，所以采样点都取背景）
bool close_enough(alg_color a, alg_color b, int tolerance) {
    const int dr = static_cast<int>(a.r) - static_cast<int>(b.r);
    const int dg = static_cast<int>(a.g) - static_cast<int>(b.g);
    const int db = static_cast<int>(a.b) - static_cast<int>(b.b);
    return (dr <= tolerance && dr >= -tolerance) &&
           (dg <= tolerance && dg >= -tolerance) &&
           (db <= tolerance && db >= -tolerance);
}

/// 把抓到的窗口画面写成 24 位 BMP（自下而上、BGR）—— 便于人眼复核，不需要编码库依赖
bool write_bmp(const char* path, const WindowCapture& cap) {
    if (!cap.valid()) return false;

    const int      row_bytes = cap.width * 3;
    const int      padding = (4 - (row_bytes % 4)) % 4;
    const int      stride = row_bytes + padding;
    const uint32_t pixels = static_cast<uint32_t>(stride) * static_cast<uint32_t>(cap.height);
    const uint32_t file_size = 54u + pixels;

    std::ofstream file(path, std::ios::binary);
    if (!file) return false;

    uint8_t header[54] = {};
    header[0] = 'B';
    header[1] = 'M';
    const uint32_t offset = 54;
    const uint32_t dib_size = 40;
    const int32_t  width = cap.width;
    const int32_t  height = cap.height;
    const uint16_t planes = 1;
    const uint16_t bpp = 24;
    std::memcpy(&header[2], &file_size, 4);
    std::memcpy(&header[10], &offset, 4);
    std::memcpy(&header[14], &dib_size, 4);
    std::memcpy(&header[18], &width, 4);
    std::memcpy(&header[22], &height, 4);
    std::memcpy(&header[26], &planes, 2);
    std::memcpy(&header[28], &bpp, 2);
    std::memcpy(&header[34], &pixels, 4);
    file.write(reinterpret_cast<const char*>(header), sizeof(header));

    std::vector<uint8_t> row(static_cast<size_t>(stride), 0);
    for (int y = cap.height - 1; y >= 0; --y) {              // BMP 自下而上
        for (int x = 0; x < cap.width; ++x) {
            const size_t src = (static_cast<size_t>(y) * cap.width + static_cast<size_t>(x)) * 4u;
            row[static_cast<size_t>(x) * 3u + 0u] = cap.bgra[src + 0u];
            row[static_cast<size_t>(x) * 3u + 1u] = cap.bgra[src + 1u];
            row[static_cast<size_t>(x) * 3u + 2u] = cap.bgra[src + 2u];
        }
        file.write(reinterpret_cast<const char*>(row.data()), stride);
    }
    return file.good();
}

} // namespace

int main(int argc, char** argv) {
    install_crash_handler();
    const bool self_test = (argc > 1 && std::strcmp(argv[1], "--selftest") == 0);
    const bool window_test = (argc > 1 && std::strcmp(argv[1], "--window-selftest") == 0);

    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = ALGUI_DEMO_FONT_UTF8;
    engine_desc.default_font_size = 15.0f;

    alg_engine* engine = alg_engine_create(&engine_desc);
    if (engine == nullptr) {
        std::printf("[AlGUI] 引擎创建失败: %s\n", alg_last_error(nullptr));
        return 1;
    }

    // 运行期查询后端能力（而不是靠 #ifdef）：彩色 emoji / GPU / 帧调度
    alg_backend_info info{};
    info.struct_size = sizeof(info);
    alg_engine_backend_info(engine, &info);

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.title_utf8 = "AlGUI v0.8 — 第二批扩展控件：复选 / 开关 / 滑块 / 进度条 / 分组框";
    window_desc.width = 900;
    window_desc.height = 790;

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

    const float bw = 180.0f;
    const float bh = 44.0f;

    const alg_rect title_rect{28.0f, 16.0f, 844.0f, 26.0f};
    alg_widget* title = alg_label_create(root, &title_rect,
                                         "AlGUI v0.8 — 前五排手写 + JSON/CSS；第六排是编辑框，第七排是第二批扩展控件");
    alg_widget_set_font_size(title, 15.5f);

    const alg_rect emoji_rect{28.0f, 46.0f, 844.0f, 24.0f};
    alg_widget* emoji = alg_label_create(root, &emoji_rect, "中文与 emoji：😀 🚀 ✨ 🧩 —— 非 BMP 走代理对");
    alg_widget_set_font_size(emoji, 13.5f);
    alg_widget_set_text_color(emoji, alg_color{190, 196, 208, 255});

    // ---- 内置按钮 ----
    alg_widget* b_normal   = add_button(root, 28.0f,  92.0f, bw, bh, "正常");
    alg_widget* b_hover    = add_button(root, 224.0f, 92.0f, bw, bh, "悬停");
    alg_widget* b_pressed  = add_button(root, 420.0f, 92.0f, bw, bh, "按下");
    alg_widget* b_checked  = add_button(root, 616.0f, 92.0f, bw, bh, "选中");
    alg_widget* b_disabled = add_button(root, 812.0f, 92.0f, 60.0f, bh, "禁");

    // 下排用 C++ 链式 API 创建（与上面的 C ABI 混用，操作的是同一批句柄）
    algui::Ui ui(root);
    algui::Button w_gradient = ui.button({28.0f, 148.0f, bw, bh}, "渐变背景")
        .theme(algui::ButtonTheme()
                   .radius(10.0f)
                   .gradient(alg_color{70, 132, 214, 255}, alg_color{36, 62, 120, 255}));
    algui::Button w_rounded = ui.button({224.0f, 148.0f, bw, bh}, "大圆角 + 边框")
        .theme(algui::ButtonTheme()
                   .radius(18.0f)
                   .border_width(2.0f)
                   .border(ALG_STATE_NORMAL, alg_color{120, 170, 240, 255})
                   .border(ALG_STATE_HOVER, alg_color{160, 200, 255, 255})
                   .gradient(alg_color{58, 88, 150, 255}, alg_color{96, 150, 220, 255}, true));
    algui::Button w_keyboard = ui.button({420.0f, 148.0f, bw, bh}, "键盘聚焦").focusable();

    alg_widget* b_gradient = w_gradient.handle();
    alg_widget* b_rounded  = w_rounded.handle();
    alg_widget* b_keyboard = w_keyboard.handle();

    alg_button_set_checkable(b_checked, 1);
    alg_button_set_checked(b_checked, 1);
    alg_widget_set_enabled(b_disabled, 0);




    alg_widget* builtin_buttons[] = {b_normal, b_hover, b_pressed, b_checked,
                                     b_disabled, b_gradient, b_rounded, b_keyboard};
    for (alg_widget* b : builtin_buttons) alg_widget_on_click(b, &on_click, nullptr);

    // ---- B) 自定义控件：注册类 → 创建实例（全程只用公共 ABI）----
    alg_widget_class ripple_class{};
    ripple_class.struct_size = sizeof(ripple_class);
    ripple_class.class_name_utf8 = "ripple_button";
    ripple_class.user_data_size = sizeof(RippleButtonState);   // 每实例私有数据（cbObjextra）
    ripple_class.flags = ALG_WCF_INTERACTIVE | ALG_WCF_FOCUSABLE;
    ripple_class.cursor = ALG_CURSOR_HAND;
    ripple_class.proc = &ripple_proc;
    ripple_class.user = nullptr;

    const int registered = alg_widget_class_register(engine, &ripple_class);

    const alg_rect ripple_rect{616.0f, 148.0f, bw, bh};
    alg_widget* ripple = registered ? alg_widget_create_ex(root, "ripple_button", &ripple_rect) : nullptr;
    if (auto* st = static_cast<RippleButtonState*>(ripple ? alg_widget_user_data(ripple) : nullptr)) {
        st->label[0] = '\0';
        std::snprintf(st->label, sizeof(st->label), "点我（自定义）");
    }
    alg_widget_set_font_size(ripple, 15.0f);

    // ---- C) 扩展控件：图片层 + 图标/状态图按钮（依然只用公共 ABI）----
    //  素材由 tools/dev/make_assets.py 生成，颜色刻意区分，便于按像素断言：
    //    icon_gear.png   32x32 金色齿轮（带 alpha）
    //    btn_skin.png    64x64 九宫格皮肤：角=红/橙/紫/青，边=绿(上下)/黄(左右)，中心=蓝
    //    btn_states.png  240x20 五态横排（48x20 一格），五格颜色各不相同
    alg_image* icon_gear  = load_asset(engine, "assets/icon_gear.png");
    alg_image* btn_skin   = load_asset(engine, "assets/btn_skin.png");
    alg_image* btn_states = load_asset(engine, "assets/btn_states.png");

    const int extras_registered = algui_extras_register(engine);   // 注册全部扩展控件
    std::printf("[AlGUI] 扩展控件类注册 %d 个（图标/图片按钮 · 编辑框 · 复选/开关/进度条/滑块/分组框）\n",
                extras_registered);

    const float ex_y = 204.0f;
    const float ex_w = 180.0f;

    // 扩展控件的创建：alg_widget_create_ex 收的是类名，与内置控件的 alg_button_create 同构
    auto create_extra = [&](const char* class_name, float x, float w) -> alg_widget* {
        const alg_rect rect{x, ex_y, w, bh};      // 具名局部量：&临时量在 C++ 里是病式
        return extras_registered ? alg_widget_create_ex(root, class_name, &rect) : nullptr;
    };

    // 图标按钮：图标在左，文本在右
    alg_widget* ex_icon = create_extra(ALGUI_CLASS_ICON_BUTTON, 28.0f, ex_w);
    alg_widget_set_text(ex_icon, "图标按钮");
    // 显式设颜色：既演示 setter，也让像素断言不跟内置按钮的默认色撞车
    algui_icon_button_set_icon(ex_icon, icon_gear);
    algui_icon_button_set_icon_size(ex_icon, 20.0f);
    algui_icon_button_set_gap(ex_icon, 8.0f);
    algui_icon_button_set_bg(ex_icon, ALG_STATE_NORMAL, alg_color{96, 82, 156, 255});
    algui_icon_button_set_bg(ex_icon, ALG_STATE_HOVER, alg_color{126, 108, 200, 255});

    // 图标按钮：图标在上（上排图标、下排文本）
    alg_widget* ex_icon_top = create_extra(ALGUI_CLASS_ICON_BUTTON, 224.0f, 84.0f);
    alg_widget_set_text(ex_icon_top, "上");
    alg_widget_set_font_size(ex_icon_top, 13.0f);
    algui_icon_button_set_icon(ex_icon_top, icon_gear);
    algui_icon_button_set_icon_align(ex_icon_top, ALGUI_ICON_TOP);
    algui_icon_button_set_icon_size(ex_icon_top, 14.0f);
    algui_icon_button_set_gap(ex_icon_top, 2.0f);
    algui_icon_button_set_radius(ex_icon_top, 14.0f);
    algui_icon_button_set_bg(ex_icon_top, ALG_STATE_NORMAL, alg_color{70, 74, 86, 255});

    // 状态图片按钮：九宫格拉伸（角不缩放、边单向、中心双向）
    // 这一个实例改用 C++ 链式封装创建，跟上面的 C ABI 写法混用，证明两套入口是同一批句柄
    algui::ImageButton w_nine = algui::image_button(ui, alg_rect{324.0f, ex_y, ex_w, bh}, "九宫格皮肤")
        .image(ALG_STATE_NORMAL, btn_skin)
        .nine_margins(16.0f);
    alg_widget* ex_nine = w_nine.handle();
    if (!extras_registered) ex_nine = nullptr;

    // 状态图片按钮：一张横排五态图，按控件状态自动取对应格
    alg_widget* ex_states = create_extra(ALGUI_CLASS_IMAGE_BUTTON, 520.0f, ex_w);
    algui_image_button_set_image(ex_states, ALG_STATE_NORMAL, btn_states);
    algui_image_button_set_states_in_row(ex_states, 5);
    alg_widget_set_text(ex_states, "五态图");

    // 同类的另一个实例 —— 演示"悬停态取第 2 格"（自检里会把鼠标移上去）
    alg_widget* ex_states_hover = create_extra(ALGUI_CLASS_IMAGE_BUTTON, 716.0f, 156.0f);
    algui_image_button_set_image(ex_states_hover, ALG_STATE_NORMAL, btn_states);
    algui_image_button_set_states_in_row(ex_states_hover, 5);
    alg_widget_set_text(ex_states_hover, "悬停看这格");

    // ---- D) 命名样式属性：这一排按钮**完全**由样式属性描述，没调用过 alg_button_set_theme ----
    //  这就是声明式样式层将来要写的那一层：写名字和值，不需要给控件加 setter。
    const float st_y = 260.0f;
    alg_widget* b_styled = add_button(root, 28.0f, st_y, bw, bh, "样式驱动");
    alg_widget* b_styled_checked = add_button(root, 224.0f, st_y, bw, bh, "样式·选中");

    const alg_color styled_bg{75, 58, 110, 255};          // #4B3A6E
    const alg_color styled_checked{192, 138, 46, 255};    // #C08A2E
    const alg_color styled_border{230, 200, 122, 255};    // #E6C87A

    for (alg_widget* b : {b_styled, b_styled_checked}) {
        // set_style_color_all = "这个属性所有状态同色"（会清掉默认主题预填的 6 个状态项）。
        // 内核不做层叠，所以"所有状态"这件事必须显式说出来。
        alg_widget_set_style_color_all(b, ALG_STYLE_BACKGROUND, styled_bg);
        alg_widget_set_style_color_all(b, ALG_STYLE_BORDER_COLOR, styled_border);
        alg_widget_set_style_color_all(b, ALG_STYLE_TEXT_COLOR, alg_color{244, 236, 220, 255});
        alg_widget_set_style_number(b, ALG_STYLE_BORDER_RADIUS, 16.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(b, ALG_STYLE_BORDER_WIDTH, 2.0f, ALG_STYLE_ANY_STATE);
    }
    // 仅覆盖"选中态"：这就是 CSS 里 :checked 伪类将来要写的那一格
    alg_widget_set_style_color(b_styled_checked, ALG_STYLE_BACKGROUND, styled_checked,
                               ALG_STATE_CHECKED);
    alg_button_set_checkable(b_styled_checked, 1);
    alg_button_set_checked(b_styled_checked, 1);

    // 自定义属性：内核不认识它，只是"名字 → 值"，扩展控件（比如涟漪）可以自己认领
    alg_widget_set_style_number(b_styled, "ripple-duration", 380.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_color(b_styled, "ripple-color", alg_color{255, 255, 255, 150},
                               ALG_STYLE_ANY_STATE);

    // ---- E) 声明式层：这一排**整排**由 JSON + CSS 生成（结构在 JSON、外观在 CSS）----
    //  重点看两件事：
    //    1) 内置按钮与扩展控件（涟漪、图标按钮）用的是同一套"type/id/class + 样式属性"
    //    2) 涟漪的时长与颜色来自 CSS —— 效果参数没有焊在控件里
    // 这一排的控件句柄**无条件**声明：ALGUI_BUILD_DECL=OFF 时它们保持 nullptr，
    // 下面的自检按"没这个控件"处理（否则关掉声明式层连 demo 都编不过 —— 那条路以前没人走过）
    alg_widget* decl_btn = nullptr;
    alg_widget* decl_ripple = nullptr;
    alg_widget* decl_icon = nullptr;
    alg_widget* decl_edit = nullptr;
    alg_widget* ctl_check1 = nullptr;
    alg_widget* ctl_check2 = nullptr;
    alg_widget* ctl_switch = nullptr;
    alg_widget* ctl_slider = nullptr;
    alg_widget* ctl_bar = nullptr;
#if defined(ALGUI_DEMO_HAS_DECL)
    {
        // 注意：JSON 里不能有裸换行（CSS 必须写在一行），
        // 否则解析器会（正确地）报 Unescaped control character —— 踩过一次，记在 HANDOFF 里。
        static const char* decl_json = R"({
          "assets": { "gear": "assets/icon_gear.png" },
          "styles": [
            "button.primary { background-color: #2E6E4E; border-radius: 14px; color: #EAF6EE; }",
            "button.primary:hover { background-color: #3E8E64; }",
            "#declRipple { background-color: #3A2E52; border-radius: 20px; color: #F0EAF8; ripple-duration: 600ms; ripple-color: rgba(255, 214, 102, 150); }",
            "#declIcon { background-color: #1E4A6E; background-image: \"@gear\"; }",
            "#declRow { }",
            "#declEdit { background-color: #262A33; color: #E8ECF4; border-color: #3E4450; border-width: 2px; border-radius: 8px; padding-x: 12px; padding-y: 6px; caret-color: #FF5C5C; max-length: 16; placeholder: \"点这里输入…\"; }",
            "#declEdit:focus { border-color: #FFB020; }",
            "#ctlGroup { background-color: #202124; border-color: #4A4F5C; border-width: 2px; border-radius: 10px; }",
            "#ctlCheck2:checked { background-color: #2E8660; border-color: #2E8660; }",
            "#ctlSwitch:checked { background-color: #2E8660; }",
            "#ctlSlider { background-color: #3A3E4A; progress-color: #3E82D6; slider-min: 0; slider-max: 100; slider-value: 75; slider-step: 5; thumb-size: 22; }",
            "#ctlBar { background-color: #3A3E4A; progress-color: #3E82D6; progress: 0; }"
          ],
          "window": { "children": [
            { "type": "button", "id": "declBtn", "class": "primary", "text": "JSON 按钮",
              "rect": [28, 326, 180, 44] },
            { "type": "ripple_button", "id": "declRipple", "text": "样式化的涟漪",
              "rect": [224, 326, 180, 44] },
            { "type": "algui.icon_button", "id": "declIcon", "text": "样式图标",
              "rect": [420, 326, 180, 44] },
            { "type": "algui.edit_box", "id": "declEdit", "text": "", "rect": [28, 574, 280, 40] },
            { "type": "algui.group_box", "id": "ctlGroup",
              "text": "v0.8 新控件（都是扩展控件：复选 / 开关 / 滑块 / 进度条；拖滑块看进度条）",
              "rect": [28, 640, 844, 124],
              "children": [
                { "type": "algui.check_box", "id": "ctlCheck1", "text": "启用动画", "rect": [44, 668, 132, 28] },
                { "type": "algui.check_box", "id": "ctlCheck2", "text": "默认勾选", "rect": [188, 668, 132, 28] },
                { "type": "algui.switch", "id": "ctlSwitch", "rect": [332, 668, 56, 28] },
                { "type": "algui.slider", "id": "ctlSlider", "rect": [406, 664, 220, 36] },
                { "type": "algui.progress_bar", "id": "ctlBar", "rect": [648, 670, 200, 24] }
              ] }
          ]}
        })";
        alg::decl::Document decl_doc = alg::decl::Document::build(engine, root, decl_json);
        std::printf("[AlGUI] 声明式层: 构建%s, 节点=%zu, 素材解码=%zu 个, 诊断 %zu 条\n",
                    decl_doc.ok() ? "成功" : "有错误",
                    decl_doc.root().count(), decl_doc.decoded_asset_count(),
                    decl_doc.diagnostics().size());
        if (!decl_doc.ok()) std::printf("%s", decl_doc.diagnostics().report().c_str());
        if (alg::decl::Node* node = decl_doc.root().find_by_id("declBtn")) decl_btn = node->widget;
        if (alg::decl::Node* node = decl_doc.root().find_by_id("declRipple")) decl_ripple = node->widget;
        if (alg::decl::Node* node = decl_doc.root().find_by_id("declIcon")) decl_icon = node->widget;
        if (alg::decl::Node* node = decl_doc.root().find_by_id("declEdit")) decl_edit = node->widget;
        if (alg::decl::Node* node = decl_doc.root().find_by_id("ctlCheck1")) ctl_check1 = node->widget;
        if (alg::decl::Node* node = decl_doc.root().find_by_id("ctlCheck2")) ctl_check2 = node->widget;
        if (alg::decl::Node* node = decl_doc.root().find_by_id("ctlSwitch")) ctl_switch = node->widget;
        if (alg::decl::Node* node = decl_doc.root().find_by_id("ctlSlider")) ctl_slider = node->widget;
        if (alg::decl::Node* node = decl_doc.root().find_by_id("ctlBar")) ctl_bar = node->widget;

        // 新控件那一排的交互接线（结构在 JSON、外观在 CSS，行为仍然可以写代码）：
        //   默认勾选第二个复选框、打开开关、拖滑块驱动进度条
        if (ctl_check2 != nullptr) algui_check_box_set_checked(ctl_check2, 1);
        if (ctl_switch != nullptr) algui_switch_set_on(ctl_switch, 1);
        if (ctl_slider != nullptr) algui_slider_on_change(ctl_slider, &on_slider_changed, nullptr);
        g_progress = ctl_bar;
        if (ctl_bar != nullptr) {
            algui_progress_bar_set_progress(ctl_bar,
                                            ctl_slider != nullptr ? algui_slider_value(ctl_slider) / 100.0f
                                                                  : 0.0f);
        }
    }
#endif

    // 这三个句柄只在声明式那段里被赋值（demo 不需要再用它们）；关掉声明式层时它们保持 nullptr，
    // 于是编译器会报"已初始化但未引用" —— 显式吃掉这个警告，而不是为了消警告去编造一次使用
    (void)decl_btn;
    (void)decl_ripple;
    (void)decl_icon;

    // ---- F) 编辑框：字符输入通路 + 字符簇光标 ----
    //  这一排演示三件事：
    //    1. 编辑框是**扩展控件**（extras/），内核里只有"字符输入"这一条通路是新增的；
    //    2. 值和控件文本是同一份数据：alg_widget_get_text 拿到真实值（密码模式也是明文）；
    //    3. 外观与行为属性全部走命名样式属性 —— 上面那个框的外观与 max-length 全写在 CSS 里。
    const float ed_y = 574.0f;
    const float ed_h = 40.0f;

    // 主编辑框（自检里被敲字的那个）：声明式层在场时它就是上面 JSON + CSS 生成的那个
    // —— 外观与行为全写在 CSS 里，这正是"扩展控件不需要声明式层加一行"的证明。
    // 关掉声明式层（ALGUI_BUILD_DECL=OFF）时用 C++ API 就地建一个等价的：
    // 那个开关的承诺是"整块能关掉"，demo 自检在两种配置下都得能跑。
    alg_widget* edit_main = decl_edit;
#if !defined(ALGUI_DEMO_HAS_DECL)
    {
        const alg_rect r{28.0f, ed_y, 280.0f, ed_h};
        edit_main = alg_widget_create_ex(root, ALGUI_CLASS_EDIT_BOX, &r);
        algui_edit_box_set_placeholder(edit_main, "点这里输入…");
        algui_edit_box_set_max_length(edit_main, 16);
        alg_widget_set_style_color_all(edit_main, ALG_STYLE_BACKGROUND, alg_color{38, 42, 51, 255});
        alg_widget_set_style_color_all(edit_main, ALG_STYLE_TEXT_COLOR, alg_color{232, 236, 244, 255});
        alg_widget_set_style_color(edit_main, ALG_STYLE_BORDER_COLOR, alg_color{62, 68, 80, 255},
                                   ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(edit_main, ALG_STYLE_BORDER_COLOR, alg_color{255, 176, 32, 255},
                                   ALG_STATE_FOCUSED);
        alg_widget_set_style_color(edit_main, ALGUI_STYLE_CARET_COLOR, alg_color{255, 92, 92, 255},
                                   ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(edit_main, ALG_STYLE_BORDER_RADIUS, 8.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(edit_main, ALG_STYLE_BORDER_WIDTH, 2.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(edit_main, ALG_STYLE_PADDING_X, 12.0f, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(edit_main, ALG_STYLE_PADDING_Y, 6.0f, ALG_STYLE_ANY_STATE);
    }
#endif
    algui::EditBox w_password = algui::edit_box(ui, alg_rect{324.0f, ed_y, 180.0f, ed_h}, "秘密123")
                                    .password()
                                    .max_length(12)
                                    .placeholder("口令");
    algui::EditBox w_readonly = algui::edit_box(ui, alg_rect{520.0f, ed_y, 180.0f, ed_h}, "只读")
                                    .readonly();
    alg_widget* edit_password = extras_registered ? w_password.handle() : nullptr;
    alg_widget* edit_readonly = extras_registered ? w_readonly.handle() : nullptr;
    // 密码框换个**独有的**底色：与窗口背景、与其它控件的颜色都不撞，
    // 于是 Linux 的 X11 窗口检查可以按"像素计数"证明编辑框真的画到了窗口里
    alg_widget_set_style_color_all(edit_password, ALG_STYLE_BACKGROUND, alg_color{110, 74, 46, 255});
    alg_widget_set_style_color_all(edit_password, ALG_STYLE_BORDER_COLOR,
                                   alg_color{156, 122, 80, 255});
    alg_widget_set_style_color_all(edit_readonly, ALG_STYLE_BACKGROUND, alg_color{36, 48, 40, 255});

    const alg_rect edit_hint_rect{716.0f, ed_y, 156.0f, ed_h};
    alg_widget* edit_hint = alg_label_create(root, &edit_hint_rect,
                                             "焦点在哪个框，字符就进哪个框\nTab 切换，Esc 退出编辑");
    alg_widget_set_font_size(edit_hint, 12.0f);
    alg_widget_set_text_wrap(edit_hint, 1);
    alg_widget_set_text_color(edit_hint, alg_color{128, 134, 148, 255});

    const alg_rect status_rect{28.0f, 384.0f, 844.0f, 26.0f};
    g_status = alg_label_create(root, &status_rect,
                                "尚未交互 —— 最后一排是编辑框：点进去敲字（中文/emoji 都试试）");
    alg_widget_set_text_color(g_status, alg_color{150, 214, 170, 255});

    std::snprintf(g_backend_buffer, sizeof(g_backend_buffer),
                  "渲染后端: %s ｜ 能力: %s%s%s%s",
                  info.name,
                  (info.flags & ALG_CAP_GPU) ? "GPU " : "",
                  (info.flags & ALG_CAP_COLOR_EMOJI) ? "彩色emoji " : "",
                  (info.flags & ALG_CAP_TIMERS) ? "帧调度 " : "",
                  (info.flags & ALG_CAP_DPI_AWARE) ? "DPI感知" : "");
    const alg_rect backend_rect{28.0f, 412.0f, 844.0f, 24.0f};
    g_backend_label = alg_label_create(root, &backend_rect, g_backend_buffer);
    alg_widget_set_font_size(g_backend_label, 13.0f);
    alg_widget_set_text_color(g_backend_label, alg_color{140, 190, 230, 255});

    const alg_rect hint_rect{28.0f, 446.0f, 844.0f, 112.0f};
    alg_widget* hint = alg_label_create(root, &hint_rect,
        "第四排靠命名样式属性描述外观；第五排整排来自 JSON + CSS（结构写 JSON、外观写 CSS，代码没设过一次颜色）。\n"
        "CSS 支持类型/.class/#id/:hover :focus 等；--变量 + var() 就是换肤入口（reapply_styles 重算）。\n"
        "涟漪的时长与颜色、图标按钮的图（background-image: \"@gear\"）都写在 CSS 里。\n"
        "最后一排是编辑框（同样只用公共 ABI 实现）：值就是控件文本，光标按字符簇走。\n"
        "密码框取回的是明文（掩码只在绘制时做）；底色/边框/内边距/光标色/max-length/占位文字全在 CSS 里。\n"
        "Tab 切换焦点，Esc 退出编辑；字符只进焦点控件 —— 这是内核 v0.7 新增的那条通路。");
    alg_widget_set_font_size(hint, 13.0f);
    alg_widget_set_text_wrap(hint, 1);
    alg_widget_set_text_color(hint, alg_color{128, 134, 148, 255});

    int exit_code = 0;
    if (self_test || window_test) {
        // 1) 内置按钮：悬停 / 按下（不抬起）
        alg_window_inject_mouse(window, 0, 224.0f + bw * 0.5f, 92.0f + bh * 0.5f);
        alg_window_inject_mouse(window, 1, 420.0f + bw * 0.5f, 92.0f + bh * 0.5f);

        // 2) 键盘：聚焦 + 空格激活 + Tab 导航
        alg_widget_set_focus(b_keyboard);
        alg_window_inject_key(window, ALG_KEY_SPACE, 0);
        alg_widget* before_tab = alg_window_focused_widget(window);
        alg_window_inject_key(window, ALG_KEY_TAB, 0);
        alg_widget* after_tab = alg_window_focused_widget(window);
        alg_window_inject_key(window, ALG_KEY_TAB, 1);
        alg_widget* after_shift_tab = alg_window_focused_widget(window);
        alg_widget_set_focus(b_keyboard);

        // 3) 自定义控件：按下 → 推进若干帧 → 涟漪应当可见
        const float rx = ripple_rect.x + 40.0f;
        const float ry = ripple_rect.y + 22.0f;
        const int builtin_after_space = g_builtin_clicks;
        alg_window_inject_mouse(window, 0, rx, ry);      // move
        alg_window_inject_mouse(window, 1, rx, ry);      // down
        for (int i = 0; i < 6; ++i) {
            alg_window_inject_tick(window, 16.0f);       // ≈96ms，涟漪应当可见
        }
        const auto* ripple_state = static_cast<const RippleButtonState*>(
            ripple ? alg_widget_user_data(ripple) : nullptr);
        const int ripple_progress_ok = ripple_state != nullptr && ripple_state->active &&
                                       ripple_state->progress > 0.1f;

        // 4) 状态图片按钮：悬停应当自动切到"第 2 格"，验证 五态图 + 状态裁决 联动
        alg_window_inject_mouse(window, 0, 740.0f, ex_y + bh * 0.5f);
        const int hover_state = ex_states_hover ? alg_widget_get_state(ex_states_hover) : -1;

        // 5) 扩展控件的 setter 也做类型校验：把内置按钮句柄传给它必须被静默拒绝（不崩、不改错内存）
        algui_icon_button_set_icon(b_normal, icon_gear);
        algui_image_button_set_states_in_row(b_normal, 5);

        // 6) 命名样式属性：读回 / 状态回退 / 差异判断 / 自定义属性
        const float radius_back =
            alg_widget_style_number(b_styled, ALG_STYLE_BORDER_RADIUS, -1.0f, ALG_STYLE_ANY_STATE);
        const alg_color any_bg =
            alg_widget_style_color(b_styled, ALG_STYLE_BACKGROUND,
                                   alg_color{0, 0, 0, 0}, ALG_STYLE_ANY_STATE);
        // 只写了"任意状态" + "选中态"：查悬停态应当拿到**任意状态**那个值
        const alg_color hover_bg =
            alg_widget_style_color(b_styled, ALG_STYLE_BACKGROUND,
                                   alg_color{0, 0, 0, 0}, ALG_STATE_HOVER);
        const alg_color checked_bg =
            alg_widget_style_color(b_styled_checked, ALG_STYLE_BACKGROUND,
                                   alg_color{0, 0, 0, 0}, ALG_STATE_CHECKED);
        // 自定义属性：内核不认识名字，但照样存得住、读得回；而且没写过状态项时会回退到任意态值
        const float ripple_ms =
            alg_widget_style_number(b_styled, "ripple-duration", -1.0f, ALG_STYLE_ANY_STATE);
        const float ripple_ms_hover =
            alg_widget_style_number(b_styled, "ripple-duration", -1.0f, ALG_STATE_HOVER);
        const char* ripple_name =
            alg_widget_style_string(b_styled, "没有的属性", "缺省值", ALG_STYLE_ANY_STATE);

        // 差异判断：写一个**相同**的值，版本号不该动（否则每次套样式都会白重绘一遍）
        const uint32_t rev_before = alg_widget_style_revision(b_styled);
        alg_widget_set_style_number(b_styled, ALG_STYLE_BORDER_RADIUS, 16.0f, ALG_STYLE_ANY_STATE);
        const uint32_t rev_same = alg_widget_style_revision(b_styled);
        alg_widget_set_style_number(b_styled, ALG_STYLE_BORDER_RADIUS, 17.0f, ALG_STYLE_ANY_STATE);
        const uint32_t rev_changed = alg_widget_style_revision(b_styled);
        alg_widget_set_style_number(b_styled, ALG_STYLE_BORDER_RADIUS, 16.0f, ALG_STYLE_ANY_STATE);

        const bool style_ok =
            radius_back == 16.0f && any_bg.r == styled_bg.r && hover_bg.r == styled_bg.r &&
            checked_bg.r == styled_checked.r && ripple_ms == 380.0f && ripple_ms_hover == 380.0f &&
            std::strcmp(ripple_name, "缺省值") == 0 && rev_same == rev_before &&
            rev_changed == rev_before + 1;

        // 6) 编辑框：字符输入真的进了焦点控件；光标按字符簇；密码框的值是明文
        //    （这条路在 tests/extras/edit_box_test.cpp 里有 55 项断言；这里只留"窗口里看得见"的那几条）
        int edit_ok = 1;
        if (edit_main == nullptr || edit_password == nullptr || edit_readonly == nullptr) {
            edit_ok = 0;
        } else {
            // 点进第一个框（鼠标点击也该聚焦 —— 焦点来源不止 Tab/程序化）
            alg_window_inject_mouse(window, 0, 40.0f, ed_y + ed_h * 0.5f);
            alg_window_inject_mouse(window, 1, 40.0f, ed_y + ed_h * 0.5f);
            alg_window_inject_mouse(window, 2, 40.0f, ed_y + ed_h * 0.5f);
            const int focus_by_click = alg_window_focused_widget(window) == edit_main ? 1 : 0;

            alg_window_inject_text(window, "AlGUI");
            alg_window_inject_text(window, "\xF0\x9F\x98\x80");          // 😀（非 BMP）
            alg_window_inject_key(window, ALG_KEY_LEFT, 0);              // 左移一格 = 跨过整个 emoji
            alg_window_inject_key(window, ALG_KEY_RIGHT, 0);             // 再右移回来
            alg_window_inject_key(window, ALG_KEY_BACKSPACE, 0);         // 退格删掉**整个** emoji 簇
            // 若光标按 wchar_t 走，上面这次退格只会删掉代理对的一半 —— 值会变成非法 UTF-8
            const char* got = alg_widget_get_text(edit_main);
            const int caret_after = algui_edit_box_caret(edit_main);
            const int length_after = algui_edit_box_length(edit_main);

            // 光标回开头：这样窗口像素自检里"光标就在内边距起点"是个确定位置
            algui_edit_box_set_caret(edit_main, 0);

            std::snprintf(g_status_buffer, sizeof(g_status_buffer),
                          "编辑框：点击聚焦=%d, 值=\"%s\", 光标=%d, 字符簇长度=%d, 修改=%d 次",
                          focus_by_click, got, caret_after, length_after,
                          algui_edit_box_edit_count(edit_main));
            alg_widget_set_text(g_status, g_status_buffer);

            edit_ok = focus_by_click && std::strcmp(got, "AlGUI") == 0 && length_after == 5 &&
                      caret_after == 5;
        }
        // 密码框：值仍然是明文（掩码只在绘制时做）；只读框：注入字符不改值
        const char* password_value = edit_password != nullptr ? alg_widget_get_text(edit_password)
                                                              : "";
        int readonly_ok = 1;
        if (edit_readonly != nullptr) {
            algui_edit_box_focus(edit_readonly);
            alg_window_inject_text(window, "不该生效");
            readonly_ok = std::strcmp(alg_widget_get_text(edit_readonly), "只读") == 0;
            algui_edit_box_focus(edit_main);          // 交还焦点，后面的像素自检靠它
            algui_edit_box_set_caret(edit_main, 0);
        }
        const bool edit_all_ok =
            edit_ok && readonly_ok && std::strcmp(password_value, "秘密123") == 0 &&
            algui_edit_box_length(edit_password) == 5;      // 秘密123 = 5 个字符簇

        // 7) 新控件那一排（JSON + CSS 生成）：值从样式属性来，交互走回调
        //    这几个值在块外留着，最后统一打印（和上面样式属性那几条一个套路）
        float slider_css_value = -1.0f;
        float slider_drag_value = -1.0f;
        float bar_driven_value = -1.0f;
        float switch_anim_value = -1.0f;
        int   controls_ok = 1;
        if (ctl_check1 == nullptr || ctl_check2 == nullptr || ctl_switch == nullptr ||
            ctl_slider == nullptr || ctl_bar == nullptr) {
            controls_ok = 0;
        } else {
            const int check2_checked = algui_check_box_is_checked(ctl_check2);   // 代码设的
            const int switch_on_before = algui_switch_is_on(ctl_switch);         // 代码设的
            const float slider_from_css = algui_slider_value(ctl_slider);        // CSS 给的 75
            slider_css_value = slider_from_css;

            // 拖滑块到 75%（x = 轨道左 417 + 198*0.75 ≈ 565）：回调应当把进度条推到 75%
            alg_window_inject_mouse(window, 0, 566.0f, 682.0f);
            alg_window_inject_mouse(window, 1, 566.0f, 682.0f);
            alg_window_inject_mouse(window, 2, 566.0f, 682.0f);
            const float bar_from_slider = algui_progress_bar_progress(ctl_bar);
            slider_drag_value = algui_slider_value(ctl_slider);
            bar_driven_value = bar_from_slider;

            // 开关要"走完动画"：注入一帧大的，让它停在最右端（像素自检依赖这个位置）
            alg_window_inject_tick(window, 500.0f);
            const float switch_anim = algui_switch_anim(ctl_switch);
            switch_anim_value = switch_anim;

            // 点一下第一个复选框：点击翻转（与空格激活同一条路径）
            alg_window_inject_mouse(window, 0, 56.0f, 682.0f);
            alg_window_inject_mouse(window, 1, 56.0f, 682.0f);
            alg_window_inject_mouse(window, 2, 56.0f, 682.0f);
            const int check1_after = algui_check_box_is_checked(ctl_check1);

            // 焦点还给编辑框要放在**最后**（下面还要按一次自定义控件），见那两行注入之后的收尾
            controls_ok = check2_checked == 1 && switch_on_before == 1 &&
                          slider_from_css > 74.9f && slider_from_css < 75.1f &&
                          bar_from_slider > 0.74f && bar_from_slider < 0.76f &&
                          switch_anim == 1.0f && check1_after == 1;
            std::snprintf(g_status_buffer, sizeof(g_status_buffer),
                          "新控件：CSS 给的滑块值=%.0f → 拖到 75%% → 进度条=%.0f%%；开关动画=%.2f；点复选框=%d",
                          slider_from_css, bar_from_slider * 100.0f, switch_anim, check1_after);
            alg_widget_set_text(g_status, g_status_buffer);
        }

        const char* output = "algui_selftest.png";

        // 6) 句柄表专项验证：失效句柄 / 类型错用 / 槽位复用 都应被确定性拒绝
        const alg_rect temp_rect{28.0f, 512.0f, 200.0f, 18.0f};
        alg_widget* doomed = alg_label_create(root, &temp_rect, "临时控件");
        alg_widget_destroy(doomed);
        const int kind_after_destroy = alg_widget_kind_of(doomed);

        // 再建一个：槽位很可能被复用，但世代号不同 —— 旧句柄必须仍然失效（防 ABA）
        alg_widget* reused = alg_label_create(root, &temp_rect, "复用槽位");
        alg_widget_set_visible(reused, 0);
        const int kind_of_stale_after_reuse = alg_widget_kind_of(doomed);

        // 类型错用：把窗口句柄当控件句柄用
        const int kind_of_window_handle =
            alg_widget_kind_of(reinterpret_cast<alg_widget*>(window));

        alg_widget_set_text(doomed, "不该生效");      // 无效句柄：应被静默拒绝，不崩
        const bool stale_rejected = (kind_after_destroy == -1) && (kind_of_stale_after_reuse == -1);
        const bool type_rejected = (kind_of_window_handle == -1);

        // 把指针移到"五态图"那个按钮上，两个目的：
        //   1. 悬停态优先于焦点态（禁用 > 按下 > 选中 > 悬停 > 焦点 > 正常），
        //      指针停在编辑框上时它显示的是 hover 边框，像素自检要的是 :focus 边框；
        //   2. 恢复五态图按钮的悬停格 —— 它那一条像素断言依赖"捕获时指针停在它上面"。
        // 顺带把自定义控件重新按下去：上面点滑块/复选框时抬起过鼠标，那个"按下态底色"的
        // 采样点本来依赖的是第 3 步一直没松开的按下状态 —— 这里显式补回来，别让它悄悄变常态。
        alg_window_inject_mouse(window, 1, ripple_rect.x + 40.0f, ripple_rect.y + 22.0f);
        alg_window_inject_mouse(window, 0, 740.0f, ex_y + bh * 0.5f);

        // 最后一次把焦点交还编辑框：**必须放在上面那次按下之后** ——
        // 鼠标按下会把焦点给被按的控件（这里就是涟漪按钮），所以要再程序化聚焦一次。
        // 于是捕获时的状态是"涟漪按着 + 编辑框有焦点"，两条像素断言才能同时成立。
        if (edit_main != nullptr) {
            algui_edit_box_focus(edit_main);
            algui_edit_box_set_caret(edit_main, 0);
        }

        const int ok = alg_window_render_to_png(window, output, 0, 0);

        // 窗口路径验证：显示窗口 → WM_PAINT 触发一次完整绘制(含 present) → 抓客户区像素比对
        int window_failed = 0;
        if (window_test) {
            alg_window_show(window);
#if defined(_WIN32)
            ::Sleep(200);                     // 等 GDI 把位块传送落地
#endif
            const WindowCapture cap = capture_window(alg_window_native_handle(window));
            if (!cap.valid()) {
                std::printf("[AlGUI] 窗口自检: 抓取客户区失败（%dx%d）\n", cap.width, cap.height);
                window_failed = 1;
            } else {
                struct Sample { int x; int y; alg_color expect; const char* name; };
                const Sample samples[] = {
                    {440, 100, alg_color{44, 76, 128, 255}, "内置按下背景"},
                    {706, 100, alg_color{46, 134, 96, 255}, "内置选中背景"},
                    {880, 460, alg_color{32, 33, 36, 255},  "窗口背景"},
                    {780, 182, alg_color{56, 62, 74, 255},  "自定义控件底色"},
                    // --- 图片层：九宫格三个区域（角 / 边 / 中心）+ 五态取格 ---
                    {330, 210, alg_color{220, 70, 70, 255},  "九宫格·左上角(红,不缩放)"},
                    {332, 226, alg_color{230, 220, 80, 255}, "九宫格·左边(黄,单向)"},
                    {350, 226, alg_color{60, 110, 200, 255}, "九宫格·中心(蓝,双向)"},
                    {540, 226, alg_color{40, 120, 196, 255}, "五态图·正常格"},
                    {740, 226, alg_color{76, 152, 226, 255}, "五态图·悬停格"},
                    // --- 图标按钮 ---
                    {40, 226, alg_color{96, 82, 156, 255},   "图标按钮底色(setter 设的)"},
                    {236, 214, alg_color{70, 74, 86, 255},   "图标按钮(上排,大圆角)"},
                    // --- 命名样式属性：外观全部来自样式，没调过 alg_button_set_theme ---
                    {60, 282, alg_color{75, 58, 110, 255},   "样式驱动底色"},
                    {256, 282, alg_color{192, 138, 46, 255}, "样式·选中态"},
                    // --- 声明式那一排：颜色全部写在 CSS 里，代码没设过任何一次 ---
                    // （关掉声明式层时这一排控件不存在，采样点自然也就不用查）
#if defined(ALGUI_DEMO_HAS_DECL)
                    {60, 348, alg_color{46, 110, 78, 255},   "JSON按钮(CSS 类选择器)"},
                    {256, 348, alg_color{58, 46, 82, 255},   "JSON涟漪(CSS 给底色)"},
                    {440, 348, alg_color{30, 74, 110, 255},  "JSON图标(CSS 给底色+图)"},
#endif
                    // --- 编辑框那一排：光标/边框/底色三种颜色分别证明三件事 ---
                    // 光标在 x = 框左 + padding-x(12) 处（光标在字符簇 0），y 取框内中线
                    {40, 594, alg_color{255, 92, 92, 255},   "编辑框·光标(CSS caret-color)"},
                    {28, 594, alg_color{255, 176, 32, 255},  "编辑框·聚焦边框(CSS :focus)"},
                    {490, 594, alg_color{110, 74, 46, 255},  "密码框底色(setter 设的)"},
                    // --- 新控件那一排：勾号是**矢量多边形**画的，开关滑块位置由动画决定 ---
                    // 勾号那个点取在"整像素都落在笔画里"的位置（边上会抗锯齿混出中间色，
                    // 第一次就取在边缘上，实得 #E6F1EC —— 半覆盖，不是白色）
                    {204, 680, alg_color{255, 255, 255, 255}, "复选·勾号(画布多边形图元)"},
                    {202, 675, alg_color{46, 134, 96, 255},   "复选·选中填充(:checked 给的色)"},
                    {334, 682, alg_color{46, 134, 96, 255},   "开关·开态轨道"},
                    {374, 682, alg_color{245, 246, 250, 255}, "开关·滑块(动画停最右端)"},
                    {450, 682, alg_color{62, 130, 214, 255},  "滑块·已走过的一段"},
                    {700, 682, alg_color{62, 130, 214, 255},  "进度条·已完成(滑块回调驱动)"},
                    {820, 682, alg_color{58, 62, 74, 255},    "进度条·轨道"},
                    {28, 700, alg_color{74, 79, 92, 255},     "分组框·边框"},
                };
                std::printf("[AlGUI] 窗口自检: 客户区 %dx%d\n", cap.width, cap.height);

                // 帧耗时实测：脏区重绘（涟漪按钮约 180x44）应远快于整窗重绘
                // 先把焦点从编辑框移开：聚焦的编辑框每帧都在闪光标，它的矩形会被并进脏区，
                // 测出来就不是"一个涟漪按钮"的代价了（脏区会变成两个控件的并集）
                alg_widget_set_focus(b_keyboard);
                alg_window_inject_mouse(window, 1, ripple_rect.x + 40.0f, ripple_rect.y + 22.0f);
                const auto t0 = std::chrono::steady_clock::now();
                constexpr int kFrames = 30;
                for (int i = 0; i < kFrames; ++i) alg_window_inject_tick(window, 16.0f);
                const auto t1 = std::chrono::steady_clock::now();
                const double per_frame =
                    std::chrono::duration<double, std::milli>(t1 - t0).count() / kFrames;
                std::printf("[AlGUI] 帧耗时: 脏区重绘 %.2f ms/帧（%d 帧，脏区约 %.0fx%.0f）\n",
                            per_frame, kFrames, (double)ripple_rect.w, (double)ripple_rect.h);
                if (write_bmp("algui_window_capture.bmp", cap)) {
                    std::printf("[AlGUI] 窗口画面已导出 -> algui_window_capture.bmp（供人眼复核）\n");
                }
                for (const Sample& s : samples) {
                    const alg_color got = cap.at(s.x, s.y);
                    const bool pass = close_enough(got, s.expect, 16);
                    std::printf("[AlGUI]   采样 %-16s (%3d,%3d) 期望 #%02X%02X%02X 实得 #%02X%02X%02X  %s\n",
                                s.name, s.x, s.y, s.expect.r, s.expect.g, s.expect.b,
                                got.r, got.g, got.b, pass ? "OK" : "不符 ✘");
                    if (!pass) window_failed = 1;
                }
            }
        }

        std::printf("[AlGUI] 后端: %s (flags=0x%X)\n", info.name, info.flags);
        std::printf("[AlGUI] 内置按钮: 空格激活=%d, Tab %s -> %s, Shift+Tab 回到 %s\n",
                    builtin_after_space,
                    before_tab == after_tab ? "未移动(异常)" : "已移动",
                    after_tab == after_shift_tab ? "未回退(异常)" : "已回退",
                    after_shift_tab == before_tab ? "原控件" : "其他控件");
        std::printf("[AlGUI] 自定义控件: 注册=%d, 实例=%s, 涟漪进行中=%s (progress=%.2f)\n",
                    registered, ripple ? "是" : "否", ripple_progress_ok ? "是" : "否",
                    ripple_state ? ripple_state->progress : 0.0f);
        std::printf("[AlGUI] 扩展控件: 注册=%d, 图标按钮=%s, 九宫格按钮=%s, 五态图按钮=%s, 悬停态=%d(%s)\n",
                    extras_registered,
                    ex_icon ? "是" : "否",
                    ex_nine ? "是" : "否",
                    ex_states ? "是" : "否",
                    hover_state, hover_state == ALG_STATE_HOVER ? "第2格" : "未切换 ✘");
        const bool extras_ok = extras_registered == 17 && ex_icon != nullptr && ex_nine != nullptr &&
                               ex_states != nullptr && icon_gear != nullptr && btn_skin != nullptr &&
                               btn_states != nullptr && hover_state == ALG_STATE_HOVER;
        std::printf("[AlGUI] 编辑框: 值=\"%s\", 光标=%d 簇, 长度=%d 簇, 修改=%d 次；"
                    "密码框值=\"%s\"(%d 簇), 只读框=%s → %s\n",
                    edit_main != nullptr ? alg_widget_get_text(edit_main) : "(无)",
                    edit_main != nullptr ? algui_edit_box_caret(edit_main) : -1,
                    edit_main != nullptr ? algui_edit_box_length(edit_main) : -1,
                    edit_main != nullptr ? algui_edit_box_edit_count(edit_main) : -1,
                    edit_password != nullptr ? password_value : "(无)",
                    edit_password != nullptr ? algui_edit_box_length(edit_password) : -1,
                    readonly_ok ? "未被改动 ✔" : "被改动了 ✘",
                    edit_all_ok ? "全部符合 ✔" : "有偏差 ✘");
        std::printf("[AlGUI] 样式属性: 读回 radius=%.1f, 任意态底色=#%02X%02X%02X, 悬停回退=#%02X%02X%02X,\n"
                    "                     选中态=#%02X%02X%02X, 自定义属性 ripple-duration=%.0f, 缺属性缺省值=%s\n"
                    "                     重复写同值 revision %s(%u→%u), 改值后 %s(%u→%u) → %s\n",
                    radius_back, any_bg.r, any_bg.g, any_bg.b, hover_bg.r, hover_bg.g, hover_bg.b,
                    checked_bg.r, checked_bg.g, checked_bg.b, ripple_ms, ripple_name,
                    rev_same == rev_before ? "未变 ✔" : "变了 ✘", rev_before, rev_same,
                    rev_changed == rev_before + 1 ? "已变 ✔" : "未变 ✘", rev_before, rev_changed,
                    style_ok ? "全部符合 ✔" : "有偏差 ✘");
        std::printf("[AlGUI] 新控件: %s\n"
                    "                     复选(代码勾选)=%d 点一下=%d, 开关=%d 动画=%.2f,\n"
                    "                     CSS 给的滑块值=%.0f → 拖到 %.0f → 进度条=%.0f%%\n",
                    controls_ok ? "全部符合 ✔" : "有偏差 ✘",
                    ctl_check2 != nullptr ? algui_check_box_is_checked(ctl_check2) : -1,
                    ctl_check1 != nullptr ? algui_check_box_is_checked(ctl_check1) : -1,
                    ctl_switch != nullptr ? algui_switch_is_on(ctl_switch) : -1,
                    switch_anim_value, slider_css_value, slider_drag_value,
                    bar_driven_value * 100.0f);
        std::printf("[AlGUI] 句柄表: 销毁后 kind=%d, 槽位复用后旧句柄 kind=%d, 窗口句柄当控件用 kind=%d → %s\n",
                    kind_after_destroy, kind_of_stale_after_reuse, kind_of_window_handle,
                    (stale_rejected && type_rejected) ? "全部被拒绝 ✔" : "拒绝逻辑异常 ✘");
        std::printf("[AlGUI] 离屏渲染%s -> %s\n", ok ? "成功" : "失败", output);

        const bool tab_ok = (before_tab != after_tab) && (after_shift_tab == before_tab);
        if (!ok || g_builtin_clicks < 1 || !tab_ok || !ripple_progress_ok || !extras_ok ||
            !style_ok || !stale_rejected || !type_rejected || !edit_all_ok || !controls_ok ||
            window_failed) {
            exit_code = 2;
        }
        if (window_test) std::printf("[AlGUI] 窗口自检%s\n", window_failed ? "失败 ✘" : "通过 ✔");
    } else {
        alg_window_show(window);
        const int rc = alg_run(engine);
        std::printf("[AlGUI] 消息循环结束, rc=%d\n", rc);
        exit_code = rc;
    }

    alg_engine_destroy(engine);
    return exit_code;
}

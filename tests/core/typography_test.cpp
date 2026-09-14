// ============================================================================
//  排版分级的断言测试（v0.9 ②）
//
//  要钉死的是"**换字体/字重真的改变了排版**"，而不是"属性值写进去了"：
//  只用属性读回做断言的话，后端完全可以把 family 丢掉、照样过 —— 所以这里靠
//  **测量宽度**：同一段文字换字族/换字重后，宽度必须变。
//
//  为什么测量要放在 paint 回调里：`alg_canvas_measure_text` 需要一个画布，
//  而画布只在控件的 paint 回调里才有（这是刻意的设计：后端句柄不外流）。
//  于是测试用一个"只测量、不绘制"的小控件，在绘制路径上把宽度记下来，
//  渲染一次之后再来断言。
//
//  省略号的说明：它的效果是**绘制**层面的（把溢出的字换成"…"），
//  没有可观测的返回值 —— 所以这里只断言属性管道（写入/读回/CSS 可写），
//  真正的观感由 dashboard 示例的截图与 png_probe 覆盖。
// ============================================================================
#include <algui/algui.h>

#include <cstdio>
#include <cstring>
#include <exception>
#include <string>

namespace {

int g_failures = 0;

void check(bool ok, const char* name, const std::string& detail = {}) {
    std::printf("[type] %-56s %s%s%s\n", name, ok ? "OK" : "不符 ✘",
                detail.empty() ? "" : "  ", detail.c_str());
    if (!ok) ++g_failures;
}

// 三个测量探针：默认 / 换字族 / 换字重
struct ProbeState { uint32_t magic = 0; int32_t kind = 0; };
float g_width[3] = {0.0f, 0.0f, 0.0f};

int32_t ALG_CALL probe_proc(alg_widget* self, int32_t event,
                            const alg_widget_event_info* info, void* /*user*/) {
    auto* state = static_cast<ProbeState*>(alg_widget_user_data(self));
    if (state == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            state->magic = 0x54595052u;   // 'TYPR'
            state->kind = 0;
            return 1;
        case ALG_WE_PAINT: {
            if (info->canvas == nullptr) return 0;
            const alg_size size = alg_canvas_measure_text(info->canvas, self,
                                                          "AlGUI 排版 Typography 12345", 0.0f);
            if (state->kind >= 0 && state->kind < 3) g_width[state->kind] = size.w;
            return 0;
        }
        default:
            return 0;
    }
}

int32_t run_checks() {
    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = "Microsoft YaHei UI";
    engine_desc.default_font_size = 14.0f;
    alg_engine* engine = alg_engine_create(&engine_desc);
    if (engine == nullptr) {
        std::printf("[type] 引擎创建失败: %s\n", alg_last_error(nullptr));
        return 1;
    }

    alg_widget_class probe_class{};
    probe_class.struct_size = sizeof(probe_class);
    probe_class.class_name_utf8 = "typography.probe";
    probe_class.user_data_size = sizeof(ProbeState);
    probe_class.flags = 0;
    probe_class.proc = &probe_proc;
    alg_widget_class_register(engine, &probe_class);

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.title_utf8 = "typography test";
    window_desc.width = 480;
    window_desc.height = 200;
    alg_window* window = alg_window_create(engine, &window_desc);
    if (window == nullptr) {
        std::printf("[type] 窗口创建失败\n");
        alg_engine_destroy(engine);
        return 1;
    }
    alg_widget* root = alg_window_root(window);

    // 三个探针：1 号换字族，2 号换字重（都用"任意状态"的样式属性落下去）
    for (int kind = 0; kind < 3; ++kind) {
        const alg_rect r{10.0f + kind * 20.0f, 10.0f, 40.0f, 20.0f};
        alg_widget* probe = alg_widget_create_ex(root, "typography.probe", &r);
        if (probe == nullptr) continue;
        if (auto* state = static_cast<ProbeState*>(alg_widget_user_data(probe))) state->kind = kind;
        if (kind == 1) alg_widget_set_font_family(probe, "Consolas");   // 等宽，宽度必然不同
        if (kind == 2) alg_widget_set_font_weight(probe, 700);
        if (kind == 2) alg_widget_set_font_size(probe, 24.0f);          // 顺带把字号也验上
    }

    // ---- 属性管道：四个排版属性都写进命名样式属性，所以要能读回、也能被 CSS 写 ----
    const alg_rect label_rect{10.0f, 60.0f, 200.0f, 20.0f};
    alg_widget* label = alg_label_create(root, &label_rect, "标题很长很长很长很长很长很长很长很长");
    alg_widget_set_font_family(label, "Consolas");
    alg_widget_set_font_weight(label, 600);
    alg_widget_set_font_italic(label, 1);
    alg_widget_set_text_ellipsis(label, 1);
    alg_widget_set_font_size(label, 17.0f);

    const char* family = alg_widget_style_string(label, ALG_STYLE_FONT_FAMILY, "", ALG_STYLE_ANY_STATE);
    const float weight = alg_widget_style_number(label, ALG_STYLE_FONT_WEIGHT, -1.0f, ALG_STYLE_ANY_STATE);
    const float italic = alg_widget_style_number(label, ALG_STYLE_FONT_ITALIC, -1.0f, ALG_STYLE_ANY_STATE);
    const float ellipsis = alg_widget_style_number(label, ALG_STYLE_TEXT_ELLIPSIS, -1.0f, ALG_STYLE_ANY_STATE);
    const float size = alg_widget_style_number(label, ALG_STYLE_FONT_SIZE, -1.0f, ALG_STYLE_ANY_STATE);
    check(std::strcmp(family, "Consolas") == 0 && weight == 600.0f && italic == 1.0f &&
              ellipsis == 1.0f && size == 17.0f,
          "四个排版属性都落在命名样式属性上（CSS 能写、能读回）",
          std::string("family=") + family + " weight=" + std::to_string(weight) +
              " italic=" + std::to_string(italic) + " ellipsis=" + std::to_string(ellipsis) +
              " size=" + std::to_string(size));

    // 直接写样式属性 = 和 setter 同一条路（同一个真源）
    alg_widget_set_style_string(label, ALG_STYLE_FONT_FAMILY, "Cascadia Mono", ALG_STYLE_ANY_STATE);
    family = alg_widget_style_string(label, ALG_STYLE_FONT_FAMILY, "", ALG_STYLE_ANY_STATE);
    check(std::strcmp(family, "Cascadia Mono") == 0,
          "样式表里写 font-family 与调 setter 是同一件事", family);

    // ---- 真排版：渲染一次（探针在绘制路径上量宽度），再断言宽度真的变了 ----
    const int rendered = alg_window_render_to_png(window, "algui_typography_test.png", 0, 0);
    check(rendered == 1, "离屏渲染成功（探针在绘制路径上量到了宽度）");
    std::printf("[type] 探针宽度: 默认=%.1f, 等宽字族=%.1f, 24px+粗=%.1f\n",
                static_cast<double>(g_width[0]), static_cast<double>(g_width[1]),
                static_cast<double>(g_width[2]));
    check(g_width[0] > 0.0f, "默认排版量到了宽度");
    check(g_width[1] != g_width[0], "换字族后排版宽度变了（family 真的到了后端）",
          std::to_string(g_width[0]) + " → " + std::to_string(g_width[1]));
    check(g_width[2] > g_width[0], "换字号+字重后宽度变大",
          std::to_string(g_width[0]) + " → " + std::to_string(g_width[2]));

    alg_engine_destroy(engine);

    if (g_failures == 0) {
        std::printf("[type] 全部通过 ✔\n");
        return 0;
    }
    std::printf("[type] 失败 %d 项 ✘\n", g_failures);
    return 1;
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        return run_checks();
    } catch (const std::exception& e) {
        std::printf("[type] 逃逸的异常: %s\n", e.what());
        return 2;
    } catch (...) {
        std::printf("[type] 逃逸的未知异常\n");
        return 3;
    }
}

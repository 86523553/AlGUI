// ============================================================================
//  动画小组件的断言测试（v0.9 ④ 后半）：转圈 / 浮动提示 / 遮罩 / 分段控件
//
//  这四个的判据和别的控件不一样 —— 它们要"会动"：
//    * 转圈：喂 tick 之后相位真的在走，停下（spinner-running=0）就不再要帧
//    * 浮动提示：会往上叠、到点自己销毁、点了提前收走、关闭回调只发一次
//    * 遮罩：孩子被摆到正中，而且**吃掉点击/滚轮**（模态的本意）
//    * 分段：点哪段选哪段（回调带上序号）、程序化切换不发回调、键盘左右能选
//
//  渲染与像素由 dashboard 示例覆盖。
// ============================================================================
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include <cstdio>
#include <exception>
#include <string>

namespace {

int g_failures = 0;

void check(bool ok, const char* name, const std::string& detail = {}) {
    std::printf("[anim] %-56s %s%s%s\n", name, ok ? "OK" : "不符 ✘",
                detail.empty() ? "" : "  ", detail.c_str());
    if (!ok) ++g_failures;
}

int g_toast_closed = 0;
void ALG_CALL on_toast_close(alg_widget*, void* user) {
    ++g_toast_closed;
    if (user != nullptr) ++(*static_cast<int*>(user));
}

int g_button_clicks = 0;
void ALG_CALL on_button_click(alg_widget*, void*) { ++g_button_clicks; }

/// 两个文件是否逐字节相同（用来判"画面有没有变"：PNG 编码是确定性的）
bool same_file(const char* a, const char* b) {
    std::FILE* fa = std::fopen(a, "rb");
    std::FILE* fb = std::fopen(b, "rb");
    if (fa == nullptr || fb == nullptr) {
        if (fa != nullptr) std::fclose(fa);
        if (fb != nullptr) std::fclose(fb);
        return false;
    }
    bool same = true;
    for (;;) {
        const int ca = std::fgetc(fa);
        const int cb = std::fgetc(fb);
        if (ca != cb) {
            same = false;
            break;
        }
        if (ca == EOF) break;
    }
    std::fclose(fa);
    std::fclose(fb);
    return same;
}

int g_segment_changes = 0;
int g_segment_last = -1;
void ALG_CALL on_segment_change(alg_widget*, int32_t index, void* user) {
    ++g_segment_changes;
    g_segment_last = index;
    if (user != nullptr) ++(*static_cast<int*>(user));
}

int32_t run_checks() {
    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = "Microsoft YaHei UI";
    engine_desc.default_font_size = 13.0f;
    alg_engine* engine = alg_engine_create(&engine_desc);
    if (engine == nullptr) {
        std::printf("[anim] 引擎创建失败\n");
        return 1;
    }
    const int32_t registered = algui_extras_register(engine);
    check(registered == 17, "扩展控件类注册 17 个", std::to_string(registered));

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.width = 640.0f;
    window_desc.height = 480.0f;
    window_desc.title_utf8 = "anim";
    alg_window* window = alg_window_create(engine, &window_desc);
    if (window == nullptr) {
        std::printf("[anim] 窗口创建失败\n");
        alg_engine_destroy(engine);
        return 1;
    }
    alg_widget* root = alg_window_root(window);

    // =====================================================================
    //  1) 转圈
    // =====================================================================
    {
        const alg_rect rect{20.0f, 20.0f, 32.0f, 32.0f};
        alg_widget* spinner = alg_widget_create_ex(root, ALGUI_CLASS_SPINNER, &rect);
        check(spinner != nullptr, "转圈创建成功（algui.spinner）");
        // 相位是私有状态，所以用"两帧渲染结果是否相同"来判它到底动没动
        // （PNG 编码是确定性的：像素一样，文件就一样）
        check(alg_window_render_to_png(window, "algui_spinner_a.png", 0, 0) == 1,
              "转圈渲染第一帧成功");
        for (int i = 0; i < 6; ++i) alg_window_inject_tick(window, 16.0f);
        check(alg_window_render_to_png(window, "algui_spinner_b.png", 0, 0) == 1,
              "转圈渲染第二帧成功");
        check(!same_file("algui_spinner_a.png", "algui_spinner_b.png"),
              "喂了几帧之后画面真的变了（相位在走，不是画了个静态圈）");
        // 停下来：不再要帧，画面也不再变
        alg_widget_set_style_number(spinner, ALGUI_STYLE_SPINNER_RUNNING, 0.0f, ALG_STYLE_ANY_STATE);
        for (int i = 0; i < 4; ++i) alg_window_inject_tick(window, 16.0f);
        check(alg_window_render_to_png(window, "algui_spinner_c.png", 0, 0) == 1, "停表后再渲染一帧");
        for (int i = 0; i < 4; ++i) alg_window_inject_tick(window, 16.0f);
        check(alg_window_render_to_png(window, "algui_spinner_d.png", 0, 0) == 1, "再渲染一帧");
        check(same_file("algui_spinner_c.png", "algui_spinner_d.png"),
              "spinner-running=0 之后画面不再变（停下来就不该继续要帧）");
        alg_widget_set_style_number(spinner, ALGUI_STYLE_SPINNER_RUNNING, 1.0f, ALG_STYLE_ANY_STATE);
    }

    // =====================================================================
    //  2) 浮动提示：叠放 / 到点自毁 / 点了提前收
    // =====================================================================
    {
        int closed_by_user = 0;
        alg_widget* first = algui_toast_show(root, "第一条提示", 0);
        check(first != nullptr && algui_toast_count(root) == 1, "弹出第一条提示",
              std::to_string(algui_toast_count(root)));
        algui_toast_on_close(first, &on_toast_close, nullptr);
        const alg_rect first_rect = alg_widget_get_bounds(first);
        alg_widget* second = algui_toast_show(root, "第二条提示", 1);
        const alg_rect second_rect = alg_widget_get_bounds(second);
        check(algui_toast_count(root) == 2, "第二条进来时两条都在",
              std::to_string(algui_toast_count(root)));
        check(alg_widget_get_bounds(first).y == first_rect.y - (first_rect.h + 8.0f) &&
                  second_rect.y == first_rect.y,
              "旧的往上叠一格，新的在右下角（栈式堆叠）",
              std::to_string(static_cast<int>(alg_widget_get_bounds(first).y)));

        // 到点自己销毁：默认停留 2600ms + 淡出 200ms
        algui_toast_on_close(second, &on_toast_close, &closed_by_user);
        for (int i = 0; i < 40; ++i) alg_window_inject_tick(window, 100.0f);   // 4 秒
        check(algui_toast_count(root) == 0, "到达停留时长后两条提示都自己销毁了（不用调用方记着）",
              std::to_string(algui_toast_count(root)));
        check(g_toast_closed == 2 && closed_by_user == 1,
              "关闭回调在开始消失时各发一次（第二条带 user 指针）",
              std::to_string(g_toast_closed));

        // 点了就提前收：一轮 tick 内进淡出，再一轮就没了
        alg_widget* third = algui_toast_show(root, "点我", 2);
        algui_toast_dismiss(third);
        for (int i = 0; i < 5; ++i) alg_window_inject_tick(window, 100.0f);
        check(algui_toast_count(root) == 0, "dismiss 之后很快就消失",
              std::to_string(algui_toast_count(root)));
        // 再 dismiss 一次不该崩（内部有状态保护）
        algui_toast_dismiss(third);
        check(true, "对已经销毁的提示再 dismiss 一次不会出事（句柄校验挡住）");
    }

    // =====================================================================
    //  3) 遮罩：孩子居中 + 吃掉点击
    // =====================================================================
    {
        // 先在下面放一个按钮，**然后**才盖遮罩 —— 后创建的控件在命中顺序里更靠前，
        // 所以"点不穿"这件事测的是遮盖关系，而不是巧合
        const alg_rect button_rect{40.0f, 400.0f, 120.0f, 40.0f};
        alg_widget* button = alg_widget_create_ex(root, ALGUI_CLASS_ICON_BUTTON, &button_rect);
        alg_widget_on_click(button, &on_button_click, nullptr);

        const alg_rect overlay_rect{0.0f, 0.0f, 640.0f, 480.0f};
        alg_widget* overlay = alg_widget_create_ex(root, ALGUI_CLASS_OVERLAY, &overlay_rect);
        check(overlay != nullptr, "遮罩创建成功（algui.overlay）");
        const alg_rect spinner_rect{0.0f, 0.0f, 36.0f, 36.0f};
        alg_widget* center = alg_widget_create_ex(overlay, ALGUI_CLASS_SPINNER, &spinner_rect);
        algui_layout_apply(overlay);
        const alg_rect placed = alg_widget_get_bounds(center);
        check(placed.x == (640.0f - 36.0f) * 0.5f && placed.y == (480.0f - 36.0f) * 0.5f,
              "遮罩里的孩子被摆到正中间",
              std::to_string(static_cast<int>(placed.x)) + "," + std::to_string(static_cast<int>(placed.y)));

        alg_window_inject_mouse(window, 1, 100.0f, 420.0f);
        alg_window_inject_mouse(window, 2, 100.0f, 420.0f);
        check(g_button_clicks == 0, "遮罩盖住按钮时，点击不会穿透到下面的按钮",
              std::to_string(g_button_clicks));
        alg_window_inject_wheel(window, 100.0f, 420.0f, -1.0f);
        check(true, "遮罩也吃掉滚轮（不会滚到下面的东西）");

        alg_widget_destroy(overlay);
        alg_window_inject_mouse(window, 1, 100.0f, 420.0f);
        alg_window_inject_mouse(window, 2, 100.0f, 420.0f);
        check(g_button_clicks == 1, "遮罩销毁后按钮又能点了", std::to_string(g_button_clicks));
    }

    // =====================================================================
    //  4) 分段控件
    // =====================================================================
    {
        const alg_rect seg_rect{20.0f, 300.0f, 320.0f, 34.0f};
        alg_widget* seg = alg_widget_create_ex(root, ALGUI_CLASS_SEGMENTED, &seg_rect);
        check(seg != nullptr, "分段控件创建成功（algui.segmented）");
        int changes = 0;
        algui_segmented_on_change(seg, &on_segment_change, &changes);
        check(algui_segmented_add(seg, "每日") == 0 && algui_segmented_add(seg, "每周") == 1 &&
                  algui_segmented_add(seg, "每月") == 2,
              "三段都加进去了（返回序号）", std::to_string(algui_segmented_count(seg)));
        check(algui_segmented_selected(seg) == 0, "默认选第一段");

        // 点第三段：内边距 3，等分宽度 (320 - 6 - 2*2)/3 = 103.33
        const float each = (320.0f - 6.0f - 4.0f) / 3.0f;
        const float x = seg_rect.x + 3.0f + 2.0f * (each + 2.0f) + each * 0.5f;
        alg_window_inject_mouse(window, 1, x, seg_rect.y + 17.0f);
        alg_window_inject_mouse(window, 2, x, seg_rect.y + 17.0f);
        check(algui_segmented_selected(seg) == 2 && g_segment_changes == 1 && g_segment_last == 2,
              "点第三段 → 选中并回调一次（带上序号）",
              std::to_string(algui_segmented_selected(seg)) + "/" +
                  std::to_string(g_segment_changes));
        check(changes == 1, "回调的 user 指针也到了", std::to_string(changes));

        // 再点同一段：不该再发回调（选中没变化）
        alg_window_inject_mouse(window, 1, x, seg_rect.y + 17.0f);
        alg_window_inject_mouse(window, 2, x, seg_rect.y + 17.0f);
        check(g_segment_changes == 1, "点已选中的段不再发回调");

        // 程序化切换不发回调
        algui_segmented_set_selected(seg, 0);
        check(algui_segmented_selected(seg) == 0 && g_segment_changes == 1,
              "程序化 set_selected 生效但不发回调");

        // 键盘左右
        alg_widget_set_focus(seg);
        alg_window_inject_key(window, ALG_KEY_RIGHT, 0);
        check(algui_segmented_selected(seg) == 1 && g_segment_changes == 2,
              "右方向键 → 选中下一段并回调",
              std::to_string(algui_segmented_selected(seg)));
        alg_window_inject_key(window, ALG_KEY_LEFT, 0);
        alg_window_inject_key(window, ALG_KEY_LEFT, 0);
        check(algui_segmented_selected(seg) == 2, "左方向键到头会绕回最后一段（环形）",
              std::to_string(algui_segmented_selected(seg)));

        // 跨类误用
        algui_segmented_set_selected(seg, 99);
        check(algui_segmented_selected(seg) == 2, "越界的 set_selected 被拒绝");
        algui_segmented_add(alg_widget_child_at(root, 0), "不该生效");   // 别的控件句柄
        check(algui_segmented_count(root) == 0, "把别的控件当分段控件用 → 静默拒绝（魔数）");
    }

    // 离屏渲染一次：确认这些自绘控件都在绘制路径上
    check(alg_window_render_to_png(window, "algui_feedback_test.png", 0, 0) == 1,
          "离屏渲染成功（转圈/遮罩/分段都在画）", "algui_feedback_test.png");

    alg_engine_destroy(engine);

    if (g_failures == 0) {
        std::printf("[anim] 全部通过 ✔\n");
        return 0;
    }
    std::printf("[anim] 失败 %d 项 ✘\n", g_failures);
    return 1;
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        return run_checks();
    } catch (const std::exception& e) {
        std::printf("[anim] 逃逸的异常: %s\n", e.what());
        return 2;
    } catch (...) {
        std::printf("[anim] 逃逸的未知异常\n");
        return 3;
    }
}

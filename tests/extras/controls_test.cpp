// ============================================================================
//  第二批扩展控件的断言测试：复选 / 开关 / 进度条 / 滑块 / 分组框
//  （对齐 ExDUIR 的 CheckBox / Switch / ProgressBar / SliderBar / GroupBox）
//
//  要钉死的东西：值从哪来（样式属性）、交互边界（区间夹取 / 端点 / 步进）、
//  动画的推进与停止、以及**指针捕获** —— 滑块拖出控件矩形还得继续跟手，
//  这条是内核新增的能力（Win32 SetCapture 语义），没有它就谈不上拖拽控件。
//
//  渲染与像素由 demo 的 --window-selftest 覆盖（勾号、开关滑块位置、进度填充、分组框边框）。
// ============================================================================
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include <cstdio>
#include <cstring>
#include <exception>
#include <string>

namespace {

int g_failures = 0;

void check(bool ok, const char* name, const std::string& detail = {}) {
    std::printf("[ctl] %-58s %s%s%s\n", name, ok ? "OK" : "不符 ✘",
                detail.empty() ? "" : "  ", detail.c_str());
    if (!ok) ++g_failures;
}

// 滑块的变化回调：只记录"值真的变了"多少次
int g_slider_changes = 0;
float g_slider_last = 0.0f;

void ALG_CALL on_slider_change(alg_widget* /*widget*/, float value, void* /*user*/) {
    ++g_slider_changes;
    g_slider_last = value;
}

int32_t run_checks() {
    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = "Microsoft YaHei UI";
    engine_desc.default_font_size = 14.0f;
    alg_engine* engine = alg_engine_create(&engine_desc);
    if (engine == nullptr) {
        std::printf("[ctl] 引擎创建失败: %s\n", alg_last_error(nullptr));
        return 1;
    }

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.title_utf8 = "controls test";
    window_desc.width = 640;
    window_desc.height = 480;
    alg_window* window = alg_window_create(engine, &window_desc);
    if (window == nullptr) {
        std::printf("[ctl] 窗口创建失败\n");
        alg_engine_destroy(engine);
        return 1;
    }
    alg_widget* root = alg_window_root(window);

    const int32_t registered = algui_extras_register(engine);
    check(registered == 17, "扩展控件类注册 17 个（第三批布局 + 第四批列表视图 + 第五批动画小组件）", std::to_string(registered));

    // =====================================================================
    //  复选框
    // =====================================================================
    const alg_rect check_rect{10.0f, 10.0f, 160.0f, 32.0f};
    alg_widget* box = alg_widget_create_ex(root, ALGUI_CLASS_CHECK_BOX, &check_rect);
    alg_widget_set_text(box, "启用");
    check(box != nullptr, "复选框创建成功");
    check(algui_check_box_is_checked(box) == 0, "初始未勾选");
    check(alg_widget_kind_of(box) == ALG_WIDGET_CUSTOM, "它是扩展控件（kind = CUSTOM）");

    // 点一次 = 勾上（点击翻转由内核的 activate 做，控件只管画）
    alg_window_inject_mouse(window, 0, 30.0f, 26.0f);
    alg_window_inject_mouse(window, 1, 30.0f, 26.0f);
    alg_window_inject_mouse(window, 2, 30.0f, 26.0f);
    check(algui_check_box_is_checked(box) == 1, "点击后勾选");
    check(alg_window_focused_widget(window) == box, "点击同时拿到焦点（可聚焦控件）");

    // 空格也能勾：走内核的"焦点控件 + 空格激活"那条默认路径
    alg_window_inject_key(window, ALG_KEY_SPACE, 0);
    check(algui_check_box_is_checked(box) == 0, "空格把勾去掉（键盘与鼠标同一条路径）");

    algui_check_box_set_checked(box, 1);
    check(algui_check_box_is_checked(box) == 1, "程序化设置生效");
    algui_check_box_set_checked(box, 0);

    // 样式属性：勾号颜色 / 方框位置都能被 CSS 改（这里只验读回，渲染在 demo 里断言）
    alg_widget_set_style_color_all(box, ALGUI_STYLE_CHECK_COLOR, alg_color{255, 0, 0, 255});
    const alg_color tick_color = alg_widget_style_color(box, ALGUI_STYLE_CHECK_COLOR,
                                                       alg_color{0, 0, 0, 0}, ALG_STYLE_ANY_STATE);
    check(tick_color.r == 255 && tick_color.g == 0, "check-color 是普通样式属性（CSS 可改）");

    // =====================================================================
    //  开关
    // =====================================================================
    const alg_rect switch_rect{200.0f, 10.0f, 64.0f, 32.0f};
    alg_widget* sw = alg_widget_create_ex(root, ALGUI_CLASS_SWITCH, &switch_rect);
    check(sw != nullptr, "开关创建成功");
    check(algui_switch_is_on(sw) == 0 && algui_switch_anim(sw) == 0.0f, "初始：关，视觉进度 0");

    alg_window_inject_mouse(window, 0, 232.0f, 26.0f);
    alg_window_inject_mouse(window, 1, 232.0f, 26.0f);
    alg_window_inject_mouse(window, 2, 232.0f, 26.0f);
    check(algui_switch_is_on(sw) == 1, "点击后逻辑值立刻变成开");
    check(algui_switch_anim(sw) < 1.0f, "视觉进度还在路上（动画没做完）",
          std::to_string(algui_switch_anim(sw)));

    // 动画由帧调度推进：注入两帧就该走一段，走完必须**停在 1**（不是无限要帧）
    alg_window_inject_tick(window, 40.0f);
    const float mid = algui_switch_anim(sw);
    check(mid > 0.0f && mid < 1.0f, "推进一帧后处于中间值", std::to_string(mid));
    alg_window_inject_tick(window, 1000.0f);
    check(algui_switch_anim(sw) == 1.0f, "再推进就精确停在 1（帧时钟自己停下）",
          std::to_string(algui_switch_anim(sw)));

    // 动画时长是样式属性：switch-duration 拉长后，一帧走得更少
    algui_switch_set_on(sw, 0);
    alg_window_inject_tick(window, 1000.0f);
    alg_widget_set_style_number(sw, ALGUI_STYLE_SWITCH_DURATION, 800.0f, ALG_STYLE_ANY_STATE);
    algui_switch_set_on(sw, 1);
    alg_window_inject_tick(window, 100.0f);
    check(algui_switch_anim(sw) > 0.05f && algui_switch_anim(sw) < 0.25f,
          "switch-duration: 800ms → 100ms 只走约 1/8", std::to_string(algui_switch_anim(sw)));
    alg_widget_reset_style(sw, ALGUI_STYLE_SWITCH_DURATION);
    alg_window_inject_tick(window, 1000.0f);

    // =====================================================================
    //  进度条（纯展示：不参与命中、不聚焦）
    // =====================================================================
    const alg_rect bar_rect{300.0f, 10.0f, 200.0f, 24.0f};
    alg_widget* bar = alg_widget_create_ex(root, ALGUI_CLASS_PROGRESS_BAR, &bar_rect);
    check(bar != nullptr, "进度条创建成功");
    check(algui_progress_bar_progress(bar) == 0.0f, "初始进度 0");

    algui_progress_bar_set_progress(bar, 0.6f);
    check(algui_progress_bar_progress(bar) > 0.59f && algui_progress_bar_progress(bar) < 0.61f,
          "设 0.6 读回 0.6", std::to_string(algui_progress_bar_progress(bar)));
    algui_progress_bar_set_progress(bar, 1.5f);
    check(algui_progress_bar_progress(bar) == 1.0f, "超出上限被夹到 1");
    algui_progress_bar_set_progress(bar, -0.5f);
    check(algui_progress_bar_progress(bar) == 0.0f, "低于下限被夹到 0");

    // 值就是样式属性：CSS 里写 progress: 0.25 直接生效
    alg_widget_set_style_number(bar, ALGUI_STYLE_PROGRESS, 0.25f, ALG_STYLE_ANY_STATE);
    check(algui_progress_bar_progress(bar) > 0.24f && algui_progress_bar_progress(bar) < 0.26f,
          "progress 是普通样式属性（CSS 能设）", std::to_string(algui_progress_bar_progress(bar)));

    alg_widget_set_focus(box);                                  // 焦点先给复选框
    alg_window_inject_mouse(window, 0, 400.0f, 22.0f);
    alg_window_inject_mouse(window, 1, 400.0f, 22.0f);
    alg_window_inject_mouse(window, 2, 400.0f, 22.0f);
    // 纯展示控件不参与命中 → 点它等于点背景（与 Win32 上点 static 控件的语义一致：
    // 焦点不落在它身上，而是被清掉）
    check(alg_window_focused_widget(window) == nullptr,
          "点进度条不会把焦点给它（flags = 0，等同点背景）");

    // =====================================================================
    //  滑块
    // =====================================================================
    const alg_rect slider_rect{10.0f, 300.0f, 200.0f, 40.0f};
    alg_widget* slider = alg_widget_create_ex(root, ALGUI_CLASS_SLIDER, &slider_rect);
    check(slider != nullptr, "滑块创建成功");
    algui_slider_on_change(slider, &on_slider_change, nullptr);
    algui_slider_set_range(slider, 0.0f, 100.0f);

    // 轨道几何：手柄直径 = 控件高度 40，所以轨道从 x+20 到 x+w-20（窗口坐标 30..190）
    algui_slider_set_value(slider, 0.0f);
    check(algui_slider_value(slider) == 0.0f, "初值 = min");

    // 点轨道中点：值应当跳到 ~50（按下即跳，与 ExDUIR 的行为一致）
    alg_window_inject_mouse(window, 0, 110.0f, 320.0f);
    alg_window_inject_mouse(window, 1, 110.0f, 320.0f);
    const float mid_value = algui_slider_value(slider);
    check(mid_value > 45.0f && mid_value < 55.0f, "按下轨道中点 → 值跳到中点附近",
          std::to_string(mid_value));

    // **指针捕获**：按住不放，把指针拖到控件**外面**（y 远离控件、x 超过右端），
    // 值必须继续跟到最大 —— 没有捕获语义这里就会断线（这是内核新增的能力）
    alg_window_inject_mouse(window, 0, 400.0f, 360.0f);
    check(algui_slider_value(slider) == 100.0f, "拖出控件矩形后仍然跟手（指针捕获）",
          std::to_string(algui_slider_value(slider)));
    alg_window_inject_mouse(window, 0, -50.0f, 360.0f);
    check(algui_slider_value(slider) == 0.0f, "拖到左侧外面 → 夹到 min",
          std::to_string(algui_slider_value(slider)));

    alg_window_inject_mouse(window, 2, -50.0f, 360.0f);        // 抬起
    const int changes_before = g_slider_changes;
    alg_window_inject_mouse(window, 0, 190.0f, 320.0f);        // 没按下：不该跟随
    check(g_slider_changes == changes_before, "抬起后指针移动不再改值",
          std::to_string(g_slider_changes));

    // 值没变就不回调（拖到同一个位置、设同一个值）
    algui_slider_set_value(slider, 77.0f);
    const int changes_after_set = g_slider_changes;
    algui_slider_set_value(slider, 77.0f);
    check(g_slider_changes == changes_after_set, "重复设同一个值不触发回调",
          std::to_string(g_slider_changes));
    check(g_slider_last == 0.0f, "程序化 set_value **不**触发回调（避免自反馈回环）",
          std::to_string(g_slider_last));

    // 拖动才回调，而且回调拿到的是当时的真实值
    alg_window_inject_mouse(window, 1, 110.0f, 320.0f);        // 按下（evt 1）：跳到中点 → 一次回调
    check(g_slider_last > 45.0f && g_slider_last < 55.0f, "拖动时回调拿到的是新值",
          std::to_string(g_slider_last));
    alg_window_inject_mouse(window, 2, 110.0f, 320.0f);

    // 键盘：步进 / Home / End（ExDUIR 只有滚轮，这里补齐）
    alg_widget_set_style_number(slider, ALGUI_STYLE_SLIDER_STEP, 5.0f, ALG_STYLE_ANY_STATE);
    algui_slider_set_value(slider, 50.0f);
    algui_slider_set_value(slider, 50.0f);
    alg_window_inject_mouse(window, 1, 110.0f, 320.0f);        // 先点一下拿焦点
    alg_window_inject_mouse(window, 2, 110.0f, 320.0f);
    const float after_click = algui_slider_value(slider);
    alg_window_inject_key(window, ALG_KEY_RIGHT, 0);
    check(algui_slider_value(slider) == after_click + 5.0f, "→ 按 step 加一步",
          std::to_string(algui_slider_value(slider)));
    alg_window_inject_key(window, ALG_KEY_LEFT, 0);
    alg_window_inject_key(window, ALG_KEY_LEFT, 0);
    check(algui_slider_value(slider) == after_click - 5.0f, "← 减一步");
    alg_window_inject_key(window, ALG_KEY_END, 0);
    check(algui_slider_value(slider) == 100.0f, "End → 到上限");
    alg_window_inject_key(window, ALG_KEY_HOME, 0);
    check(algui_slider_value(slider) == 0.0f, "Home → 到下限");

    // Tab 必须放行（否则焦点锁死在滑块里），其余键被认领
    alg_widget_set_focus(slider);
    alg_window_inject_key(window, ALG_KEY_TAB, 0);
    check(alg_window_focused_widget(window) != slider, "Tab 放行 → 焦点导航照常");

    // 区间：换区间后旧值被夹回
    algui_slider_set_value(slider, 90.0f);
    algui_slider_set_range(slider, 10.0f, 20.0f);
    check(algui_slider_value(slider) == 20.0f, "换区间后旧值被夹回上限",
          std::to_string(algui_slider_value(slider)));
    algui_slider_set_range(slider, 50.0f, 10.0f);              // 非法区间
    check(algui_slider_value(slider) == 20.0f, "非法区间（max < min）被整句忽略，值不变");

    // CSS 能设初值：slider-value 就是普通样式属性
    alg_widget_set_style_number(slider, ALGUI_STYLE_SLIDER_VALUE, 15.0f, ALG_STYLE_ANY_STATE);
    check(algui_slider_value(slider) == 15.0f, "slider-value 是普通样式属性（CSS/JSON 能设）");

    // =====================================================================
    //  分组框（纯容器：不参与命中，子控件照常工作）
    // =====================================================================
    const alg_rect group_rect{10.0f, 120.0f, 300.0f, 140.0f};
    alg_widget* group = alg_widget_create_ex(root, ALGUI_CLASS_GROUP_BOX, &group_rect);
    alg_widget_set_text(group, "外观");
    check(group != nullptr, "分组框创建成功");
    check(std::strcmp(alg_widget_get_text(group), "外观") == 0, "标题就是控件文本");

    const alg_rect inner_rect{24.0f, 150.0f, 160.0f, 28.0f};
    alg_widget* inner = alg_widget_create_ex(group, ALGUI_CLASS_CHECK_BOX, &inner_rect);
    alg_widget_set_text(inner, "圆角");
    check(inner != nullptr, "子控件加在分组框里（嵌套容器）");

    // 点子控件：命中的是子控件（分组框不抢）
    alg_window_inject_mouse(window, 0, 70.0f, 164.0f);
    alg_window_inject_mouse(window, 1, 70.0f, 164.0f);
    alg_window_inject_mouse(window, 2, 70.0f, 164.0f);
    check(algui_check_box_is_checked(inner) == 1, "分组框里的子控件照常响应点击");
    check(alg_window_focused_widget(window) == inner, "焦点落在子控件上（不是分组框）");

    // 点分组框的空白处：同样等于点背景 —— 分组框自己不接焦点，也不会"吃掉"点击
    alg_widget_set_focus(inner);
    alg_window_inject_mouse(window, 0, 290.0f, 250.0f);
    alg_window_inject_mouse(window, 1, 290.0f, 250.0f);
    alg_window_inject_mouse(window, 2, 290.0f, 250.0f);
    check(alg_window_focused_widget(window) != group, "分组框不抢焦点");
    check(alg_window_focused_widget(window) == nullptr, "点分组框背景等同点背景（焦点被清）");

    // =====================================================================
    //  类型校验：把别的控件句柄传给这批 setter 必须被静默拒绝
    // =====================================================================
    algui_check_box_set_checked(slider, 1);
    algui_switch_set_on(box, 1);
    algui_progress_bar_set_progress(box, 0.9f);
    algui_slider_set_value(box, 42.0f);
    check(algui_check_box_is_checked(slider) == 0 && algui_switch_is_on(box) == 0 &&
              algui_progress_bar_progress(box) == 0.0f && algui_slider_value(box) == 0.0f,
          "跨类句柄误用全部被静默拒绝（魔数校验）");

    // =====================================================================
    //  画布新增的多边形图元：边界参数不能崩
    // =====================================================================
    {
        alg_canvas* canvas = nullptr;
        const alg_point triangle[3] = {{0.0f, 0.0f}, {10.0f, 0.0f}, {5.0f, 8.0f}};
        alg_canvas_fill_polygon(canvas, triangle, 3, alg_color{255, 255, 255, 255});  // canvas = NULL
        const int ok = alg_window_render_to_png(window, "algui_controls_test.png", 320, 200);
        check(ok == 1, "离屏渲染仍然可用（多边形图元没有破坏绘制路径）");
    }

    alg_engine_destroy(engine);

    if (g_failures == 0) {
        std::printf("[ctl] 全部通过 ✔\n");
        return 0;
    }
    std::printf("[ctl] 失败 %d 项 ✘\n", g_failures);
    return 1;
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        return run_checks();
    } catch (const std::exception& e) {
        std::printf("[ctl] 逃逸的异常: %s\n", e.what());
        return 2;
    } catch (...) {
        std::printf("[ctl] 逃逸的未知异常\n");
        return 3;
    }
}

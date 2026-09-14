// ============================================================================
//  滚轮与布局的断言测试（v0.9 ③）
//
//  这一批的新能力有三样，都要钉住：
//    * **滚轮投递**：指针下的控件先收；它返回 0 就沿**父链上浮**（嵌套滚动区靠这条）
//    * **裁剪孩子**：opt-in 的 alg_widget_set_clip_children（滚动区/圆角卡）
//    * **布局在绘制时结算**：行/列/网格容器每次绘制按规则摆一遍孩子，
//      所以"容器自己的矩形变了 → 下一帧就跟着变"（不需要尺寸变化通知，也不需要手算坐标）
//
//  渲染与像素由 dashboard 示例覆盖（滚动后的内容位置、网格卡片位置）。
// ============================================================================
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include <cstdio>
#include <exception>
#include <string>

namespace {

int g_failures = 0;

void check(bool ok, const char* name, const std::string& detail = {}) {
    std::printf("[lay] %-58s %s%s%s\n", name, ok ? "OK" : "不符 ✘",
                detail.empty() ? "" : "  ", detail.c_str());
    if (!ok) ++g_failures;
}

std::string rect_str(const alg_rect& r) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.0f,%.0f %.0fx%.0f", static_cast<double>(r.x),
                  static_cast<double>(r.y), static_cast<double>(r.w), static_cast<double>(r.h));
    return buf;
}

// 一个"滚轮计数器"控件：用来观察滚轮到底投给了谁
struct WheelSpy { uint32_t magic; int32_t notches; int32_t consume; };
int32_t ALG_CALL wheel_spy_proc(alg_widget* self, int32_t event,
                                const alg_widget_event_info* info, void* /*user*/) {
    auto* spy = static_cast<WheelSpy*>(alg_widget_user_data(self));
    if (spy == nullptr) return 0;
    switch (event) {
        case ALG_WE_INIT:
            spy->magic = 0x53505921u;   // 'SPY!'
            spy->notches = 0;
            spy->consume = 0;
            return 1;
        case ALG_WE_WHEEL:
            spy->notches += static_cast<int32_t>(info->delta > 0 ? 1 : (info->delta < 0 ? -1 : 0));
            return spy->consume;        // 认领与否由测试决定（用来验证上浮）
        default:
            return 0;
    }
}

WheelSpy* spy_of(alg_widget* widget) {
    auto* spy = static_cast<WheelSpy*>(alg_widget_user_data(widget));
    return spy != nullptr && spy->magic == 0x53505921u ? spy : nullptr;
}

int32_t run_checks() {
    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = "Microsoft YaHei UI";
    engine_desc.default_font_size = 13.0f;
    alg_engine* engine = alg_engine_create(&engine_desc);
    if (engine == nullptr) {
        std::printf("[lay] 引擎创建失败\n");
        return 1;
    }

    alg_widget_class spy_class{};
    spy_class.struct_size = sizeof(spy_class);
    spy_class.class_name_utf8 = "layout.wheel_spy";
    spy_class.user_data_size = sizeof(WheelSpy);
    // 参与命中：滚轮只投给**参与命中**的控件（透明的装饰面板不该把滚轮吃掉），
    // 所以这个"计数小控件"必须声明 interactive，否则它永远收不到滚轮
    spy_class.flags = ALG_WCF_INTERACTIVE;
    spy_class.proc = &wheel_spy_proc;
    alg_widget_class_register(engine, &spy_class);
    algui_extras_register(engine);

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.title_utf8 = "layout test";
    window_desc.width = 640;
    window_desc.height = 480;
    alg_window* window = alg_window_create(engine, &window_desc);
    if (window == nullptr) {
        std::printf("[lay] 窗口创建失败\n");
        alg_engine_destroy(engine);
        return 1;
    }
    alg_widget* root = alg_window_root(window);

    // =====================================================================
    //  1) 滚动区：内容高于视口 → 能滚、能夹住、滚到头把滚轮交出去
    // =====================================================================
    const alg_rect view_rect{10.0f, 10.0f, 200.0f, 100.0f};
    alg_widget* view = alg_widget_create_ex(root, ALGUI_CLASS_SCROLL_VIEW, &view_rect);
    check(view != nullptr, "滚动区创建成功");
    alg_widget_set_style_number(view, ALGUI_STYLE_CONTENT_HEIGHT, 400.0f, ALG_STYLE_ANY_STATE);

    // 内容：三个 60px 高的块。坐标是**窗口坐标**（这里滚动区原点正好在 (10,10)，
    // 所以看起来像"相对滚动区左上角"的内容坐标）
    for (int i = 0; i < 3; ++i) {
        const alg_rect item_rect{10.0f, 10.0f + static_cast<float>(i) * 60.0f, 160.0f, 50.0f};
        alg_widget* item = alg_widget_create_ex(view, "layout.wheel_spy", &item_rect);
        (void)item;
    }
    check(algui_scroll_view_content_height(view) == 400.0f, "内容高度读得到（样式属性覆盖）",
          std::to_string(algui_scroll_view_content_height(view)));

    // 滚轮在滚动区里：往下滚（delta 为负）→ 偏移变大
    alg_window_inject_wheel(window, 100.0f, 50.0f, -1.0f);
    const float after_one = algui_scroll_view_offset(view);
    check(after_one > 0.0f, "滚轮向下 → 内容上移（偏移变大）", std::to_string(after_one));

    algui_scroll_view_set_offset(view, 10000.0f);       // 故意滚过头
    check(algui_scroll_view_offset(view) == 300.0f, "滚到头被夹住（内容 400 - 视口 100）",
          std::to_string(algui_scroll_view_offset(view)));
    algui_scroll_view_set_offset(view, -50.0f);
    check(algui_scroll_view_offset(view) == 0.0f, "往上滚过头也被夹住（偏移不会为负）");

    // 滚到头以后还继续滚：滚动区应当**返回 0**（没认领），让父级接管
    algui_scroll_view_set_offset(view, 300.0f);
    WheelSpy* spy = nullptr;
    alg_widget* first_item = alg_widget_child_at(view, 0);
    if (first_item != nullptr) spy = spy_of(first_item);
    if (spy != nullptr) { spy->notches = 0; spy->consume = 1; }
    alg_window_inject_wheel(window, 100.0f, 50.0f, -1.0f);   // 已经到底，还往下滚
    check(algui_scroll_view_offset(view) == 300.0f, "到底后偏移不再变");

    // 让孩子认领：指针下那个控件先收滚轮（这里内容块返回 1 = 认领）
    algui_scroll_view_set_offset(view, 0.0f);
    if (spy != nullptr) spy->notches = 0;
    alg_window_inject_wheel(window, 100.0f, 30.0f, -1.0f);   // 指针在第一个内容块上
    check(spy != nullptr && spy->notches == -1, "指针下的控件先收到滚轮（局部坐标投递）",
          spy != nullptr ? std::to_string(spy->notches) : "无");

    // 孩子不认领（consume = 0）→ 上浮给滚动区
    if (spy != nullptr) { spy->consume = 0; spy->notches = 0; }
    algui_scroll_view_set_offset(view, 0.0f);
    alg_window_inject_wheel(window, 100.0f, 30.0f, -1.0f);
    check(spy != nullptr && spy->notches == -1 && algui_scroll_view_offset(view) > 0.0f,
          "子控件不认领 → 滚轮上浮到滚动区（嵌套滚动区靠这条）",
          std::to_string(algui_scroll_view_offset(view)));

    // bring-into-view
    algui_scroll_view_set_offset(view, 0.0f);
    alg_widget* third = alg_widget_child_at(view, 2);
    const int scrolled = third != nullptr ? algui_scroll_view_scroll_to(view, third) : 0;
    check(scrolled == 1 && algui_scroll_view_offset(view) > 0.0f, "滚到某个孩子可见",
          std::to_string(algui_scroll_view_offset(view)));

    // =====================================================================
    //  2) 裁剪开关：opt-in，默认不裁
    // =====================================================================
    const alg_rect plain_rect{240.0f, 10.0f, 100.0f, 80.0f};
    alg_widget* plain = alg_widget_create_ex(root, ALGUI_CLASS_COLUMN, &plain_rect);
    check(plain != nullptr, "列容器创建成功");

    // =====================================================================
    //  3) 列容器：孩子按内容高度依次排开 + 间距
    // =====================================================================
    alg_widget_set_style_number(plain, ALGUI_STYLE_GAP, 10.0f, ALG_STYLE_ANY_STATE);
    for (int i = 0; i < 3; ++i) {
        const alg_rect r{0.0f, 0.0f, 80.0f, 20.0f};
        alg_widget* child = alg_widget_create_ex(plain, "layout.wheel_spy", &r);
        (void)child;
    }
    algui_layout_apply(plain);
    const alg_rect c0 = alg_widget_get_bounds(alg_widget_child_at(plain, 0));
    const alg_rect c1 = alg_widget_get_bounds(alg_widget_child_at(plain, 1));
    const alg_rect c2 = alg_widget_get_bounds(alg_widget_child_at(plain, 2));
    check(c0.y == 10.0f && c1.y == 40.0f && c2.y == 70.0f,
          "列容器：20 高 + 10 间距 → y = 10/40/70",
          rect_str(c0) + " " + rect_str(c1) + " " + rect_str(c2));
    check(c0.x == 240.0f && c0.w == 100.0f, "列容器：孩子横向对齐容器（x 与宽度被接管）",
          rect_str(c0));

    // 容器自己变高/变宽之后：**不用通知**，下一次结算就跟上（撑满父控件那条也靠它）
    const alg_rect moved{300.0f, 100.0f, 120.0f, 80.0f};
    alg_widget_set_bounds(plain, &moved);
    algui_layout_apply(plain);
    const alg_rect m0 = alg_widget_get_bounds(alg_widget_child_at(plain, 0));
    check(m0.x == 300.0f && m0.y == 100.0f && m0.w == 120.0f,
          "容器改位置/尺寸后，孩子跟着重排（不依赖尺寸变化通知）", rect_str(m0));

    // =====================================================================
    //  4) 行容器 + 网格容器
    // =====================================================================
    const alg_rect row_rect{10.0f, 140.0f, 300.0f, 40.0f};
    alg_widget* row = alg_widget_create_ex(root, ALGUI_CLASS_ROW, &row_rect);
    alg_widget_set_style_number(row, ALGUI_STYLE_GAP, 10.0f, ALG_STYLE_ANY_STATE);
    for (int i = 0; i < 3; ++i) {
        const alg_rect r{0.0f, 0.0f, 50.0f, 30.0f};
        alg_widget* child = alg_widget_create_ex(row, "layout.wheel_spy", &r);
        (void)child;
    }
    algui_layout_apply(row);
    const alg_rect r0 = alg_widget_get_bounds(alg_widget_child_at(row, 0));
    const alg_rect r1 = alg_widget_get_bounds(alg_widget_child_at(row, 1));
    const alg_rect r2 = alg_widget_get_bounds(alg_widget_child_at(row, 2));
    check(r0.x == 10.0f && r1.x == 70.0f && r2.x == 130.0f,
          "行容器：50 宽 + 10 间距 → x = 10/70/130",
          rect_str(r0) + " " + rect_str(r1) + " " + rect_str(r2));

    // 网格：4 列，gap 10，容器宽 400 → 列宽 (400 - 30)/4 = 92.5
    const alg_rect grid_rect{0.0f, 200.0f, 400.0f, 200.0f};
    alg_widget* grid = alg_widget_create_ex(root, ALGUI_CLASS_GRID, &grid_rect);
    alg_widget_set_style_number(grid, ALGUI_STYLE_GRID_COLUMNS, 4.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(grid, ALGUI_STYLE_GAP, 10.0f, ALG_STYLE_ANY_STATE);
    struct CellSpec { int col; int row; int col_span; int row_span; };
    const CellSpec cells[] = {{0, 0, 2, 1}, {2, 0, 2, 1}, {0, 1, 1, 1}, {1, 1, 1, 1}};
    for (const CellSpec& c : cells) {
        const alg_rect r{0.0f, 0.0f, 40.0f, 30.0f};
        alg_widget* cell = alg_widget_create_ex(grid, "layout.wheel_spy", &r);
        if (cell == nullptr) continue;
        alg_widget_set_style_number(cell, ALGUI_STYLE_GRID_COL, static_cast<float>(c.col), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(cell, ALGUI_STYLE_GRID_ROW, static_cast<float>(c.row), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(cell, ALGUI_STYLE_GRID_COL_SPAN, static_cast<float>(c.col_span), ALG_STYLE_ANY_STATE);
        alg_widget_set_style_number(cell, ALGUI_STYLE_GRID_ROW_SPAN, static_cast<float>(c.row_span), ALG_STYLE_ANY_STATE);
    }
    algui_layout_apply(grid);
    const alg_rect g0 = alg_widget_get_bounds(alg_widget_child_at(grid, 0));
    const alg_rect g1 = alg_widget_get_bounds(alg_widget_child_at(grid, 1));
    const alg_rect g2 = alg_widget_get_bounds(alg_widget_child_at(grid, 2));
    check(g0.w == 195.0f && g0.x == 0.0f, "网格：跨 2 列 = 92.5*2 + 10 = 195", rect_str(g0));
    check(g1.x == 205.0f, "网格：第 3 列起 = 2*(92.5+10) = 205", rect_str(g1));
    check(g2.y == 240.0f && g0.y == 200.0f,
          "网格：第二行 y = 200 + 30(行高由孩子定) + 10(gap) = 240",
          rect_str(g0) + " " + rect_str(g2));

    // =====================================================================
    //  5) 撑满父控件：容器跟着父矩形走（这就是"改尺寸不用重算每个控件"）
    //     父级用一个**普通容器**：如果是列/行容器，它会接管孩子的 x/w ——
    //     "撑满父控件"只在父级不管几何时才有意义。
    // =====================================================================
    const alg_rect outer_rect{20.0f, 420.0f, 500.0f, 50.0f};
    alg_widget* outer = alg_container_create(root, &outer_rect);
    const alg_rect inner_rect{0.0f, 0.0f, 10.0f, 10.0f};
    alg_widget* inner_box = alg_widget_create_ex(outer, ALGUI_CLASS_COLUMN, &inner_rect);
    alg_widget_set_style_number(inner_box, ALGUI_STYLE_FILL_PARENT, 1.0f, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(inner_box, ALGUI_STYLE_FILL_MARGIN, 6.0f, ALG_STYLE_ANY_STATE);
    algui_layout_apply(outer);
    const alg_rect filled = alg_widget_get_bounds(inner_box);
    check(filled.x == 26.0f && filled.y == 426.0f && filled.w == 488.0f && filled.h == 38.0f,
          "fill-parent：撑满父矩形并留 6px 白边", rect_str(filled));
    // 父容器一改尺寸，子容器下一帧自动跟上（不需要任何通知）
    const alg_rect outer_bigger{20.0f, 420.0f, 600.0f, 80.0f};
    alg_widget_set_bounds(outer, &outer_bigger);
    algui_layout_apply(outer);
    const alg_rect filled2 = alg_widget_get_bounds(inner_box);
    check(filled2.w == 588.0f && filled2.h == 68.0f, "父容器改尺寸 → 子容器自动跟上",
          rect_str(filled2));

    // =====================================================================
    //  6) 滚动区**先被布局挪到位、再往里塞内容**：新孩子不该再吃一次位置差值
    //     （这是 dashboard 里最顺手的写法：网格先把滚动区摆好，然后按视口矩形填行。
    //      没有这条区分时，行会被"位置差值"再推一遍，内容高度凭空多出一段。）
    // =====================================================================
    {
        const alg_rect late_rect{20.0f, 520.0f, 200.0f, 100.0f};
        alg_widget* late_view = alg_widget_create_ex(root, ALGUI_CLASS_SCROLL_VIEW, &late_rect);
        // 先结算一次（相当于被容器布局摆过），再按当前坐标填 12 个 40px 间距、36px 高的孩子
        algui_scroll_view_set_offset(late_view, 0.0f);
        for (int i = 0; i < 12; ++i) {
            const alg_rect r{late_rect.x, late_rect.y + static_cast<float>(i) * 40.0f, 180.0f, 36.0f};
            alg_widget* item = alg_widget_create_ex(late_view, "layout.wheel_spy", &r);
            (void)item;
        }
        check(algui_scroll_view_content_height(late_view) == 476.0f,
              "后加的内容：内容高 = 11*40 + 36 = 476（新孩子没被位置差值多推一次）",
              std::to_string(algui_scroll_view_content_height(late_view)));
        const alg_rect first = alg_widget_get_bounds(alg_widget_child_at(late_view, 0));
        check(first.y == late_rect.y, "后加的首行贴着视口顶部（坐标就是创建时给的）",
              rect_str(first));
    }

    alg_engine_destroy(engine);

    if (g_failures == 0) {
        std::printf("[lay] 全部通过 ✔\n");
        return 0;
    }
    std::printf("[lay] 失败 %d 项 ✘\n", g_failures);
    return 1;
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        return run_checks();
    } catch (const std::exception& e) {
        std::printf("[lay] 逃逸的异常: %s\n", e.what());
        return 2;
    } catch (...) {
        std::printf("[lay] 逃逸的未知异常\n");
        return 3;
    }
}

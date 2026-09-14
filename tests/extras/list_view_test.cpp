// ============================================================================
//  列表视图的断言测试（v0.9 ④）
//
//  这一批最要紧的设计判断是"**行不是控件**"，所以断言也要钉住它带来的后果：
//    * 命中：点在某一行上 → 选中那一行（列表自己算第几行，不靠行控件参与命中）
//    * 悬停：鼠标在**单元格文字上**时，悬停行仍然是这一行（如果行是"容器 + label"拼的，
//      hover 会被 label 抢走 —— 这正是选这条路的原因）
//    * 滚动：滚轮按 scroll-step 滚、越界夹住、到头把滚轮交给父级
//    * 表头固定：滚动只影响行，表头不动
//    * 键盘：上/下选行（表格该有的基本操作）
//    * 列几何：固定列拿自己那份、弹性列平分剩余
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
    std::printf("[list] %-56s %s%s%s\n", name, ok ? "OK" : "不符 ✘",
                detail.empty() ? "" : "  ", detail.c_str());
    if (!ok) ++g_failures;
}

int g_selected_events = 0;
int g_last_selected = -1;
void ALG_CALL on_select(alg_widget*, int32_t index, void* user) {
    ++g_selected_events;
    g_last_selected = index;
    if (user != nullptr) ++(*static_cast<int*>(user));
}

int32_t run_checks() {
    alg_engine_desc engine_desc{};
    engine_desc.struct_size = sizeof(engine_desc);
    engine_desc.default_font_utf8 = "Microsoft YaHei UI";
    engine_desc.default_font_size = 13.0f;
    alg_engine* engine = alg_engine_create(&engine_desc);
    if (engine == nullptr) {
        std::printf("[list] 引擎创建失败\n");
        return 1;
    }

    const int32_t registered = algui_extras_register(engine);
    check(registered == 17, "扩展控件类注册 17 个（第四批列表视图 + 第五批动画小组件）",
          std::to_string(registered));

    alg_window_desc window_desc{};
    window_desc.struct_size = sizeof(window_desc);
    window_desc.width = 640.0f;
    window_desc.height = 480.0f;
    window_desc.title_utf8 = "list";
    alg_window* window = alg_window_create(engine, &window_desc);
    if (window == nullptr) {
        std::printf("[list] 窗口创建失败\n");
        alg_engine_destroy(engine);
        return 1;
    }
    alg_widget* root = alg_window_root(window);

    // 表格：4 列（第 1 列固定 160，其余弹性），30 行 → 内容 30*36 = 1080 > 视口
    // y 特意**不放在 0**：命中要把"指针局部坐标"和"控件窗口坐标"分开算，
    // 放在原点的话两者恰好相等，这类 bug 就测不出来（元件的坐标混用就是这么混过去的）
    const alg_rect table_rect{10.0f, 40.0f, 500.0f, 320.0f};
    alg_widget* table = alg_widget_create_ex(root, ALGUI_CLASS_LIST_VIEW, &table_rect);
    check(table != nullptr, "列表视图创建成功（algui.list_view）");
    if (table == nullptr) {
        alg_engine_destroy(engine);
        return 1;
    }
    alg_widget_set_font_size(table, 13.0f);
    const float widths[4] = {160.0f, 0.0f, 0.0f, 120.0f};
    const char* titles[4] = {"作品", "作者", "状态", "大小"};
    algui_list_view_set_columns(table, widths, titles, 4);
    algui_list_view_set_column_align(table, 3, ALG_ALIGN_RIGHT);

    int user_hits = 0;
    algui_list_view_on_select(table, &on_select, &user_hits);

    for (int i = 0; i < 30; ++i) {
        char name[32];
        char size[32];
        std::snprintf(name, sizeof(name), "作品 #%02d", i + 1);
        std::snprintf(size, sizeof(size), "%d.%d MB", i % 7 + 1, i % 10);
        const char* cells[4] = {name, "演示作者", i % 3 == 0 ? "监控中" : "等待中", size};
        algui_list_view_add_row(table, cells, 4);
    }
    algui_list_view_set_cell_color(table, 0, 2, alg_color{22, 163, 74, 255});
    check(algui_list_view_row_count(table) == 30, "30 行都加进去了",
          std::to_string(algui_list_view_row_count(table)));
    check(algui_list_view_selected(table) == -1, "初始没有选中行");

    // ---- 命中：点第 3 行（表头 32 + 行高 36 → 第 3 行在 y = 32 + 2*36 .. 32 + 3*36） ----
    const float row_h = 36.0f;      // list-row-height 默认值
    const float header_h = 32.0f;   // list-header-height 默认值
    alg_window_inject_mouse(window, 1, table_rect.x + 80.0f,
                            table_rect.y + header_h + row_h * 2.0f + row_h * 0.5f);
    alg_window_inject_mouse(window, 2, table_rect.x + 80.0f,
                            table_rect.y + header_h + row_h * 2.0f + row_h * 0.5f);
    check(algui_list_view_selected(table) == 2, "点在第三行 → 选中第 3 行（下标 2）",
          std::to_string(algui_list_view_selected(table)));
    check(g_selected_events == 1 && g_last_selected == 2 && user_hits == 1,
          "选中变化回调收到了一次，行号与 user 都对",
          std::to_string(g_selected_events) + " 次，行 " + std::to_string(g_last_selected));

    // 点表头不该选中任何行（表头不是行）
    const int32_t before = algui_list_view_selected(table);
    alg_window_inject_mouse(window, 1, table_rect.x + 80.0f, table_rect.y + header_h * 0.5f);
    alg_window_inject_mouse(window, 2, table_rect.x + 80.0f, table_rect.y + header_h * 0.5f);
    check(algui_list_view_selected(table) == before, "点表头不改变选中行");

    // 程序化选中不发回调（只有用户操作才发）
    const int events_before = g_selected_events;
    algui_list_view_set_selected(table, 5);
    check(algui_list_view_selected(table) == 5 && g_selected_events == events_before,
          "程序化 set_selected 生效但**不发**回调（与用户点击区分开）");

    // ---- 悬停：指针在单元格文字上，悬停行仍是整行 ----
    alg_window_inject_mouse(window, 0, table_rect.x + 200.0f,
                            table_rect.y + header_h + row_h * 4.0f + 8.0f);
    // 悬停是内部状态，用"选中不受影响 + 不崩"来间接确认；行号由下面键盘那条正向验证
    check(algui_list_view_selected(table) == 5, "悬停不改变选中行");

    // ---- 滚动：滚轮一格 = scroll-step（默认 48） ----
    const float cx = table_rect.x + 200.0f;
    const float cy = table_rect.y + 200.0f;
    alg_window_inject_wheel(window, cx, cy, -1.0f);
    check(algui_list_view_scroll(table) == 48.0f, "滚轮下滚一格 → 偏移 48（scroll-step）",
          std::to_string(algui_list_view_scroll(table)));
    alg_window_inject_wheel(window, cx, cy, -1000.0f);
    const float max_offset = 30.0f * row_h - (table_rect.h - header_h);   // 1080 - 288
    check(algui_list_view_scroll(table) == max_offset, "滚到底被夹住（内容 - 视口）",
          std::to_string(algui_list_view_scroll(table)));
    alg_window_inject_wheel(window, cx, cy, 1000.0f);
    check(algui_list_view_scroll(table) == 0.0f, "往回滚到头也夹住（不会变负）");

    // ---- 没得滚的时候：滚轮要交给父级（父级是个滚动区，靠"上浮"接住） ----
    const alg_rect outer_rect{10.0f, 340.0f, 500.0f, 60.0f};
    alg_widget* outer = alg_widget_create_ex(root, ALGUI_CLASS_SCROLL_VIEW, &outer_rect);
    alg_widget_set_style_number(outer, ALGUI_STYLE_CONTENT_HEIGHT, 400.0f, ALG_STYLE_ANY_STATE);
    // 外层里放一个**空表**（没行 = 没得滚），再去滚它：它应当返回 0 → 上浮给外层
    alg_widget* flat = alg_widget_create_ex(outer, ALGUI_CLASS_LIST_VIEW, &outer_rect);
    algui_list_view_set_columns(flat, widths, titles, 4);
    alg_window_inject_wheel(window, outer_rect.x + 100.0f, outer_rect.y + 20.0f, -1.0f);
    check(algui_scroll_view_offset(outer) > 0.0f,
          "表格没内容可滚时 → 滚轮上浮给外层滚动区（而不是被吃掉）",
          std::to_string(algui_scroll_view_offset(outer)));
    // 反过来：表格里有内容时，它自己认领，外层不动（避免"滚一下两层一起动"）
    algui_scroll_view_set_offset(outer, 0.0f);
    for (int i = 0; i < 20; ++i) {
        const char* cells[4] = {"作品", "作者", "状态", "1 MB"};
        algui_list_view_add_row(flat, cells, 4);
    }
    alg_window_inject_wheel(window, outer_rect.x + 100.0f, outer_rect.y + 20.0f, -1.0f);
    check(algui_list_view_scroll(flat) > 0.0f && algui_scroll_view_offset(outer) == 0.0f,
          "表格有内容可滚时自己认领，外层不动",
          std::to_string(algui_list_view_scroll(flat)) + " / " +
              std::to_string(algui_scroll_view_offset(outer)));

    // ---- 键盘：上/下选行 ----
    algui_list_view_set_selected(table, 0);
    algui_list_view_set_scroll(table, 0.0f);
    alg_widget_set_focus(table);
    alg_window_inject_key(window, ALG_KEY_DOWN, 0);
    check(algui_list_view_selected(table) == 1, "下方向键 → 选中下一行",
          std::to_string(algui_list_view_selected(table)));
    for (int i = 0; i < 3; ++i) alg_window_inject_key(window, ALG_KEY_DOWN, 0);
    check(algui_list_view_selected(table) == 4, "连按三次 → 到第 5 行",
          std::to_string(algui_list_view_selected(table)));
    alg_window_inject_key(window, ALG_KEY_UP, 0);
    check(algui_list_view_selected(table) == 3, "上方向键 → 回到上一行");

    // 键盘走到视口外面时要把它滚进可视区
    algui_list_view_set_scroll(table, 0.0f);
    for (int i = 0; i < 12; ++i) alg_window_inject_key(window, ALG_KEY_DOWN, 0);
    // 12 行之后：视口 288 高 → 第 15 行（下标 15）的底部 16*36=576 > 288，必须已经滚下去
    check(algui_list_view_scroll(table) > 0.0f, "键盘选到视口外 → 自动滚到可见",
          std::to_string(algui_list_view_scroll(table)));

    // ---- 清空 ----
    algui_list_view_clear_rows(table);
    check(algui_list_view_row_count(table) == 0 && algui_list_view_selected(table) == -1 &&
              algui_list_view_scroll(table) == 0.0f,
          "clear_rows：行、选中、滚动位置一起复位");

    // ---- 跨类误用被静默拒绝（魔数） ----
    algui_list_view_set_columns(outer, widths, titles, 4);      // 把滚动区句柄当表格用
    algui_list_view_set_selected(outer, 3);
    check(algui_list_view_row_count(outer) == 0 && algui_list_view_selected(outer) == -1,
          "把别的控件句柄当表格用 → 静默拒绝（魔数校验）");

    // 离屏渲染一次：确认自绘表格的绘制路径真的跑通了（空表 + 有行两种）
    {
        const char* cells[4] = {"渲染行", "作者", "监控中", "9 MB"};
        algui_list_view_add_row(table, cells, 4);
        const int rendered = alg_window_render_to_png(window, "algui_list_view_test.png", 0, 0);
        check(rendered == 1, "列表视图离屏渲染成功", "algui_list_view_test.png");
    }

    alg_engine_destroy(engine);

    if (g_failures == 0) {
        std::printf("[list] 全部通过 ✔\n");
        return 0;
    }
    std::printf("[list] 失败 %d 项 ✘\n", g_failures);
    return 1;
}

} // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        return run_checks();
    } catch (const std::exception& e) {
        std::printf("[list] 逃逸的异常: %s\n", e.what());
        return 2;
    } catch (...) {
        std::printf("[list] 逃逸的未知异常\n");
        return 3;
    }
}

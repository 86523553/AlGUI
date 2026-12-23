// 经营报表。用底部标签切换明细和图表，右侧选择器可直接修改报表样式。
// algui_office_demo [--page 1|2] [--shot report.png]
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include <cstdio>
#include <cstring>

namespace {

#ifdef _WIN32
constexpr const char* font = "Microsoft YaHei UI";
#else
constexpr const char* font = "Noto Sans CJK SC";
#endif

constexpr alg_color ink{27, 42, 67, 255};
constexpr alg_color muted{83, 102, 127, 255};
constexpr alg_color blue{35, 93, 196, 255};
constexpr alg_color white{255, 255, 255, 255};

alg_widget label(alg_widget parent, alg_rect bounds, const char* text, float size,
                 alg_color color = ink, int weight = 400, alg_halign align = ALG_ALIGN_LEFT) {
    const alg_widget w = alg_label_create(parent, &bounds, text);
    alg_widget_set_font_size(w, size);
    alg_widget_set_font_weight(w, weight);
    alg_widget_set_text_color(w, color);
    alg_widget_set_text_align(w, align, ALG_VALIGN_MIDDLE);
    return w;
}

constexpr alg_color paper{243, 246, 251, 255};
constexpr alg_color teal{11, 147, 126, 255};
constexpr alg_color amber{232, 147, 46, 255};
constexpr alg_color violet{133, 100, 198, 255};
constexpr int width = 1152, height = 700;

// 数字以万元计。明细表、季度对比和地区占比都读取这一份数据。
constexpr const char* regions[] = {"华东", "华南", "华北", "西部"};
constexpr const char* quarters[] = {"第一季度", "第二季度", "第三季度"};
constexpr alg_color colors[] = {blue, teal, amber, violet};
constexpr alg_color quarter_colors[] = {{151, 195, 248, 255}, {85, 146, 230, 255}, blue};
constexpr float revenue[3][4] = {
    {1280, 980, 840, 620},
    {1460, 1120, 910, 790},
    {1620, 1290, 1050, 960}
};

struct Workbook {
    alg_widget pages[2]{};
    alg_widget table = 0, lines = 0, hatch = 0;
    alg_widget pie = 0, bar = 0;
    bool depth = true;
};

// 在控件下方画纸张、页脚分隔线和右侧工具区。
int32_t ALG_CALL paint_sheet(alg_widget, int32_t event, const alg_widget_event_info* info, void*) {
    if (event != ALG_WE_PAINT || !info || !info->canvas) return 0;
    const alg_rect page{42, 40, 798, 606};
    const alg_rect divider{76, 574, 722, 1};
    const alg_rect tools{856, 0, 296, 666};
    alg_canvas_fill_rect(info->canvas, &page, white);
    alg_canvas_fill_rect(info->canvas, &divider, {217, 226, 239, 255});
    alg_canvas_fill_rect(info->canvas, &tools, white);
    return 1;
}

void ALG_CALL select_sheet(alg_widget, int32_t index, void* user) {
    auto& book = *static_cast<Workbook*>(user);
    alg_widget_set_visible(book.pages[0], index == 0);
    alg_widget_set_visible(book.pages[1], index == 1);
}

void ALG_CALL set_line(alg_widget, int32_t line, void* user) {
    const auto table = static_cast<Workbook*>(user)->table;
    algui_slash_table_set_outer_border(table, line, 1.4f, {45, 76, 124, 255});
}

void ALG_CALL set_fill(alg_widget, int32_t hatch, void* user) {
    const auto table = static_cast<Workbook*>(user)->table;
    for (int c = 0; c < 6; ++c)
        algui_slash_table_set_cell_bg(table, 5, c, {235, 244, 255, 255}, hatch,
                                      {164, 196, 235, 148});
}

void ALG_CALL reset_style(alg_widget, void* user) {
    auto& book = *static_cast<Workbook*>(user);
    algui_style_picker_set_value(book.lines, ALGUI_LINE_THICK_THIN);
    algui_style_picker_set_value(book.hatch, ALGUI_HATCH_FDIAG);
    set_line(book.lines, ALGUI_LINE_THICK_THIN, user);
    set_fill(book.hatch, ALGUI_HATCH_FDIAG, user);
}

void build_table(alg_widget parent, Workbook& book) {
    const alg_rect bounds{76, 193, 730, 320};
    auto table = book.table = algui_slash_table_create(parent, &bounds);
    alg_widget_set_font_size(table, 15);
    algui_slash_table_set_size(table, 6, 6);
    algui_slash_table_set_row_height(table, 0, 64);
    algui_slash_table_set_col_width(table, 0, 142);
    for (int i = 1; i < 6; ++i) {
        algui_slash_table_set_row_height(table, i, 50);
        algui_slash_table_set_col_width(table, i, 116);
    }
    const char* diagonal[] = {"区域", "季度"};
    algui_slash_table_set_diagonal_header(table, 1, diagonal, 2);
    algui_slash_table_set_header_border(table, ALGUI_LINE_DOUBLE_EQUAL, 1, {76, 113, 160, 255});
    algui_slash_table_set_grid_border(table, ALGUI_LINE_SOLID, 1, {199, 211, 228, 255});
    for (int c = 0; c < 6; ++c)
        algui_slash_table_set_cell_bg(table, 0, c, {228, 239, 253, 255}, ALGUI_HATCH_NONE, {});
    for (int q = 0; q < 3; ++q) algui_slash_table_set_cell_text(table, 0, q + 1, quarters[q]);
    algui_slash_table_set_cell_text(table, 0, 4, "累计营收");
    algui_slash_table_set_cell_text(table, 0, 5, "三季度环比");

    float total[3]{};
    for (int r = 0; r < 5; ++r) {
        algui_slash_table_set_cell_text(table, r + 1, 0, r < 4 ? regions[r] : "合计");
        char text[32];
        float values[3]{};
        for (int q = 0; q < 3; ++q) {
            values[q] = r < 4 ? revenue[q][r] : total[q];
            if (r < 4) total[q] += values[q];
            std::snprintf(text, sizeof(text), "%.0f", values[q]);
            algui_slash_table_set_cell_text(table, r + 1, q + 1, text);
        }
        std::snprintf(text, sizeof(text), "%.0f", values[0] + values[1] + values[2]);
        algui_slash_table_set_cell_text(table, r + 1, 4, text);
        std::snprintf(text, sizeof(text), "%+.1f%%", 100.0 * (values[2] / values[1] - 1));
        algui_slash_table_set_cell_text(table, r + 1, 5, text);
    }
    algui_slash_table_set_cell_tip(table, algui_cell_tip_create(parent));
}

void build_report(Workbook& book) {
    const auto page = book.pages[0];

    const alg_rect horizontal{28, 0, 828, 26};
    const auto hr = algui_ruler_create(page, &horizontal);
    algui_ruler_set_orientation(hr, ALGUI_RULER_HORIZONTAL);
    algui_ruler_set_unit(hr, ALGUI_RULER_UNIT_PX);
    algui_ruler_set_origin(hr, 14);
    algui_ruler_set_scale(hr, 1.05f);
    algui_ruler_set_margins(hr, 14, 16);
    algui_ruler_set_indents(hr, 34, 34, 756);
    alg_widget_set_font_size(hr, 10);

    const alg_rect vertical{0, 26, 28, 640};
    const auto vr = algui_ruler_create(page, &vertical);
    algui_ruler_set_orientation(vr, ALGUI_RULER_VERTICAL);
    algui_ruler_set_unit(vr, ALGUI_RULER_UNIT_MM);
    algui_ruler_set_origin(vr, 14);
    algui_ruler_set_margins(vr, 14, 20);
    alg_widget_set_font_size(vr, 10);

    label(page, {76, 68, 530, 25}, "财务部    /    2026 年 9 月", 13, muted);
    label(page, {76, 102, 724, 40}, "区域销售季报", 26, ink, 700);
    label(page, {76, 150, 480, 25}, "2026 年 1 月至 9 月", 14, muted);
    label(page, {590, 150, 208, 25}, "单位  万元", 14, muted, 400, ALG_ALIGN_RIGHT);
    build_table(page, book);
    label(page, {76, 526, 715, 26}, "三季度各区域营收均有增长，西部增幅最高，环比增长 21.5%。", 13, muted);
    label(page, {76, 584, 500, 28}, "编制    预算分析组", 13, muted);
    label(page, {560, 584, 238, 28}, "2026 年 9 月 30 日", 13, muted, 400, ALG_ALIGN_RIGHT);

    label(page, {880, 24, 248, 34}, "表格格式", 19, ink, 700);
    label(page, {880, 78, 248, 26}, "外边框", 14, ink, 600);
    const alg_rect lines{880, 115, 248, 258};
    book.lines = algui_style_picker_create(page, &lines);
    algui_style_picker_set_kind(book.lines, ALGUI_STYLE_PICK_LINE);
    algui_style_picker_set_preview_color(book.lines, {45, 76, 124, 255});
    algui_style_picker_on_change(book.lines, set_line, &book);

    label(page, {880, 396, 248, 26}, "合计行底纹", 14, ink, 600);
    const alg_rect hatch{880, 436, 248, 110};
    book.hatch = algui_style_picker_create(page, &hatch);
    algui_style_picker_set_kind(book.hatch, ALGUI_STYLE_PICK_HATCH);
    algui_style_picker_set_preview_color(book.hatch, {77, 128, 190, 255});
    algui_style_picker_on_change(book.hatch, set_fill, &book);

    const alg_rect reset{880, 584, 248, 38};
    const auto button = alg_button_create(page, &reset, "恢复默认格式");
    alg_widget_on_click(button, reset_style, &book);
    reset_style(button, &book);
}

// 矢量画布里的图形可单独拖动、旋转和缩放。
void build_workflow(alg_widget page) {
    label(page, {28, 438, 320, 30}, "报表审批流程", 16, ink, 700);
    label(page, {530, 438, 380, 30}, "拖动节点调整位置", 13, muted, 400, ALG_ALIGN_RIGHT);
    const alg_rect bounds{28, 480, 888, 158};
    const auto canvas = algui_vector_canvas_create(page, &bounds);
    algui_vector_canvas_set_show_grid(canvas, 1, 18);

    const char* steps[] = {"汇总数据", "财务复核", "部门签批", "归档"};
    const int kinds[] = {ALGUI_SHAPE_FLOW_DOCUMENT, ALGUI_SHAPE_ROUND_RECT,
                         ALGUI_SHAPE_FLOW_PROCESS, ALGUI_SHAPE_ELLIPSE};
    constexpr alg_color fills[] = {{227, 239, 255, 255}, {226, 248, 241, 255},
                                   {255, 245, 223, 255}, {244, 238, 255, 255}};
    for (int i = 0; i < 4; ++i) {
        const float x = 36.0f + i * 224.0f;
        algui_vector_shape node{};
        node.kind = kinds[i];
        node.bounds = {x, 51, 144, 60};
        node.fill = fills[i];
        node.stroke = colors[i];
        node.stroke_width = 1.5f;
        node.line_style = ALGUI_LINE_SOLID;
        node.label_utf8 = steps[i];
        const auto id = algui_vector_canvas_add_shape(canvas, &node);
        if (i == 1) algui_vector_canvas_select(canvas, id, 0);
        if (i == 3) break;
        algui_vector_shape arrow{};
        arrow.kind = ALGUI_SHAPE_ARROW_LINE;
        arrow.bounds = {x + 158, 69, 52, 24};
        arrow.stroke = muted;
        arrow.line_style = ALGUI_LINE_SOLID;
        arrow.stroke_width = 1.6f;
        arrow.end_arrow = ALGUI_ARROW_STEALTH;
        algui_vector_canvas_add_shape(canvas, &arrow);
    }

    label(page, {942, 438, 182, 30}, "归档样章", 16, ink, 700);
    const alg_rect seal_bounds{954, 480, 158, 158};
    const auto seal = algui_seal_stamp_create(page, &seal_bounds);
    algui_seal_stamp_set_shape(seal, ALGUI_SEAL_CIRCLE);
    algui_seal_stamp_set_top_text(seal, "区域销售季报");
    algui_seal_stamp_set_center_text(seal, "归档样章");
    algui_seal_stamp_set_bottom_text(seal, "2026.09");
    algui_seal_stamp_set_top_arc_deg(seal, 150);
}

void ALG_CALL toggle_depth(alg_widget button, void* user) {
    auto& book = *static_cast<Workbook*>(user);
    book.depth = !book.depth;
    algui_bar_chart_set_depth_3d(book.bar, book.depth ? 9.0f : 0.0f);
    algui_pie_chart_set_depth_3d(book.pie, book.depth ? 12.0f : 0.0f);
    alg_widget_set_text(button, book.depth ? "切换为平面图" : "切换为立体图");
}

void build_charts(Workbook& book) {
    const auto page = book.pages[1];
    label(page, {28, 20, 325, 38}, "区域销售分析", 24, ink, 700);
    label(page, {206, 26, 520, 30}, "2026 年前三季度", 14, muted);
    const alg_rect change{984, 21, 140, 36};
    const auto button = alg_button_create(page, &change, "切换为平面图");
    alg_widget_on_click(button, toggle_depth, &book);

    label(page, {28, 82, 525, 30}, "各区域季度营收（万元）", 16, ink, 700);
    const alg_rect bars{28, 123, 520, 288};
    book.bar = algui_bar_chart_create(page, &bars);
    algui_bar_chart_set_categories(book.bar, regions, 4);
    for (int q = 0; q < 3; ++q)
        algui_bar_chart_add_series(book.bar, quarters[q], revenue[q], 4, quarter_colors[q]);
    algui_bar_chart_set_depth_3d(book.bar, 9);
    algui_bar_chart_set_show_values(book.bar, 1);
    algui_bar_chart_set_show_legend(book.bar, 1);

    label(page, {572, 82, 260, 30}, "三季度营收占比", 16, ink, 700);
    const alg_rect pie{572, 123, 264, 288};
    book.pie = algui_pie_chart_create(page, &pie);
    for (int i = 0; i < 4; ++i)
        algui_pie_chart_add_slice(book.pie, regions[i], revenue[2][i], colors[i]);
    algui_pie_chart_set_depth_3d(book.pie, 12);
    algui_pie_chart_set_explode(book.pie, 0, 6);
    algui_pie_chart_set_label_mode(book.pie, ALGUI_PIE_LABEL_PERCENT);

    label(page, {860, 82, 264, 30}, "三季度回款进度", 16, ink, 700);
    const alg_rect donut{860, 123, 264, 288};
    const auto payment = algui_pie_chart_create(page, &donut);
    algui_pie_chart_add_slice(payment, "已回款", 82, teal);
    algui_pie_chart_add_slice(payment, "未回款", 18, amber);
    algui_pie_chart_set_donut_ratio(payment, 0.55f);
    algui_pie_chart_set_label_mode(payment, ALGUI_PIE_LABEL_PERCENT);
    build_workflow(page);
}

void build_workbook(alg_widget root, Workbook& book, int page) {
    const alg_rect sheet{0, 0, width, 666};
    book.pages[0] = alg_widget_create_ex(root, "office.report", &sheet);
    book.pages[1] = alg_container_create(root, &sheet);
    build_report(book);
    build_charts(book);

    const alg_rect tabs_rect{0, 666, width, 34};
    const auto tabs = algui_sheet_tabs_create(root, &tabs_rect);
    algui_sheet_tabs_add(tabs, "区域销售季报", blue);
    algui_sheet_tabs_add(tabs, "销售分析", teal);
    algui_sheet_tabs_set_active(tabs, page - 1);
    algui_sheet_tabs_on_change(tabs, select_sheet, &book);
    select_sheet(tabs, page - 1, &book);
}

} // namespace

int main(int argc, char** argv) {
    const char* shot = nullptr;
    int page = 1;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--shot") == 0 && i + 1 < argc) shot = argv[++i];
        else if (std::strcmp(argv[i], "--page") == 0 && i + 1 < argc &&
                 (std::strcmp(argv[i + 1], "1") == 0 || std::strcmp(argv[i + 1], "2") == 0))
            page = argv[++i][0] - '0';
        else {
            std::fprintf(stderr, "Usage: algui_office_demo [--page 1|2] [--shot report.png]\n");
            return 2;
        }
    }

    alg_engine_desc ed{};
    ed.struct_size = sizeof(ed);
    ed.default_font_utf8 = font;
    ed.default_font_size = 14;
    const auto engine = alg_engine_create(&ed);
    if (!engine) return 1;
    algui_extras_register(engine);
    alg_widget_class report{};
    report.struct_size = sizeof(report);
    report.class_name_utf8 = "office.report";
    report.proc = paint_sheet;
    if (!alg_widget_class_register(engine, &report)) {
        alg_engine_destroy(engine);
        return 1;
    }

    alg_window_desc desc{};
    desc.struct_size = sizeof(desc);
    desc.title_utf8 = "区域销售季报 · AlGUI";
    desc.width = width;
    desc.height = height;
    const auto window = alg_window_create(engine, &desc);
    Workbook book;
    int result = 1;
    if (window) {
        alg_window_set_background_color(window, paper);
        build_workbook(alg_window_root(window), book, page);
        if (shot) result = alg_window_render_to_png(window, shot, width, height) ? 0 : 1;
        else {
            alg_window_show(window);
            result = alg_run(engine);
        }
        alg_window_destroy(window);
    }
    alg_engine_destroy(engine);
    return result;
}

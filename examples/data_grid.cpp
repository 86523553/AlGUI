// 销售订单。点击列标题排序，双击单元格修改，Tab 继续录入。
// algui_data_grid [--edit] [--shot orders.png]
#include <algui/algui.h>
#include <algui/algui_extras.h>

#include <array>
#include <cstdlib>
#include <string>
#include <vector>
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

// 表格按需取数。排序时只改变显示顺序，订单数据仍按编号保存。
using Order = std::array<std::string, 8>;
struct Orders {
    alg_widget grid = 0;
    alg_widget summary = 0;
    std::vector<Order> rows{
        {"SO-260901", "华东智造", "工业视觉套件 Pro", "上海", "12800.00", "12", "已发货", "随货附镜头校准报告"},
        {"SO-260902", "星辰精密机电", "多轴运动控制卡", "苏州", "4650.00", "35", "待复核", "周三前加急发出"},
        {"SO-260903", "凌云自动化", "伺服驱动一体机", "深圳", "8920.00", "18", "已发货", "分两批交付"},
        {"SO-260904", "海川新能源", "电池检测仪", "宁德", "24500.00", "6", "生产中", "配套夹具单独装箱"},
        {"SO-260905", "天工智能装备", "协作机械臂", "杭州", "36800.00", "4", "待复核", "确认末端夹具型号"},
        {"SO-260906", "北辰半导体", "晶圆外观复检台", "无锡", "58200.00", "2", "生产中", "洁净室防静电包装"},
        {"SO-260907", "中科光电仪器", "激光测振传感头", "合肥", "15400.00", "9", "草稿", "待确认现场所需光纤延长线长度及接口型号"},
        {"SO-260908", "鼎盛轨道交通", "车载计算终端", "成都", "7350.00", "28", "已发货", "附耐温测试报告"},
        {"SO-260909", "蓝鲸海洋工程", "水下采集箱", "青岛", "19600.00", "5", "生产中", "含水密接插件"},
        {"SO-260910", "启航复合材料", "超声探伤仪", "西安", "42100.00", "3", "待复核", "安排工程师上门调试"},
        {"SO-260911", "远川电子", "导轨式电源", "南京", "380.00", "48", "已发货", "送至二期厂房"},
        {"SO-260912", "明合测控", "温湿度记录仪", "武汉", "760.00", "20", "生产中", "按合同编号贴标"},
    };

    void refresh_summary() const {
        int review = 0, shipped = 0;
        for (const auto& row : rows) {
            review += row[6] == "待复核";
            shipped += row[6] == "已发货";
        }
        char text[128];
        std::snprintf(text, sizeof(text), "共 %zu 笔订单      待复核 %d 笔      已发货 %d 笔",
                      rows.size(), review, shipped);
        alg_widget_set_text(summary, text);
    }
};

int32_t ALG_CALL row_count(void* user) {
    return static_cast<int32_t>(static_cast<Orders*>(user)->rows.size());
}

int32_t ALG_CALL cell_text(void* user, int32_t row, int32_t col, char* buf, int32_t capacity) {
    if (row < 0 || row >= row_count(user) || col < 0 || col >= 8) return 0;
    const auto& text = static_cast<Orders*>(user)->rows[row][col];
    int32_t n = static_cast<int32_t>(text.size());
    if (buf && capacity > n) std::memcpy(buf, text.c_str(), text.size() + 1);
    return n;
}

int32_t ALG_CALL compare(void* user, int32_t lhs, int32_t rhs, int32_t col) {
    const auto& rows = static_cast<Orders*>(user)->rows;
    if (col == 4 || col == 5) {
        const double a = std::strtod(rows[lhs][col].c_str(), nullptr);
        const double b = std::strtod(rows[rhs][col].c_str(), nullptr);
        return (a > b) - (a < b);
    }
    return rows[lhs][col].compare(rows[rhs][col]);
}

void ALG_CALL commit(alg_widget grid, int32_t display, int32_t col, const char* text, void* user) {
    auto& orders = *static_cast<Orders*>(user);
    const auto row = algui_list_view_model_row(grid, display);
    if (row < 0 || row >= row_count(user) || col <= 0 || col >= 8) return;
    orders.rows[row][col] = text ? text : "";
    algui_list_view_notify(grid, row, 1);
    if (col == 6) orders.refresh_summary();
}

// 整块填充时，先按原来的显示顺序写完所有格，再通知表格重排。
int32_t ALG_CALL commit_block(alg_widget grid, int32_t first, int32_t left,
                              int32_t height, int32_t width, const char* const* cells,
                              int32_t, void* user) {
    auto& orders = *static_cast<Orders*>(user);
    for (int32_t r = 0; r < height; ++r) {
        const auto row = algui_list_view_model_row(grid, first + r);
        if (row < 0 || row >= row_count(user)) continue;
        for (int32_t c = 0; c < width; ++c) {
            const char* text = cells[r * width + c];
            if (text && left + c > 0 && left + c < 8)
                orders.rows[row][left + c] = text;
        }
    }
    algui_list_view_notify(grid, 0, row_count(user));
    orders.refresh_summary();
    return 1;
}

// 只接管状态列的绘制，其他列交回表格。下拉框和排序仍然使用原始文本。
int32_t ALG_CALL draw_status(alg_widget grid, alg_canvas* canvas, int32_t id, int32_t col,
                             const alg_rect* cell, void* user) {
    if (col != 6 || id < 0 || id >= row_count(user)) return 0;
    const auto& status = static_cast<Orders*>(user)->rows[id][col];
    alg_color fg = muted, bg{237, 241, 246, 255};
    if (status == "已发货") { fg = {6, 117, 87, 255}; bg = {219, 246, 235, 255}; }
    else if (status == "生产中") { fg = blue; bg = {226, 237, 255, 255}; }
    else if (status == "待复核") { fg = {161, 87, 13, 255}; bg = {255, 239, 210, 255}; }
    else if (status != "草稿") return 0;
    const alg_rect tag{cell->x + (cell->w - 68) / 2, cell->y + (cell->h - 24) / 2, 68, 24};
    alg_canvas_fill_round_rect(canvas, &tag, 5, bg);
    alg_canvas_draw_text_sized(canvas, grid, status.c_str(), &tag, fg, ALG_ALIGN_CENTER,
                               ALG_VALIGN_MIDDLE, 12);
    return 1;
}

void ALG_CALL edit_status(alg_widget, void* user) {
    auto grid = static_cast<Orders*>(user)->grid;
    int32_t row = 0, col = 0;
    if (algui_list_view_selected_cell(grid, &row, &col) &&
        algui_list_view_edit_cell(grid, row, 6)) {
        const auto combo = algui_list_view_editing_widget(grid);
        algui_combo_box_set_open(combo, 1);
    }
}

void ALG_CALL undo(alg_widget, void* user) {
    algui_list_view_undo(static_cast<Orders*>(user)->grid);
}

void ALG_CALL redo(alg_widget, void* user) {
    algui_list_view_redo(static_cast<Orders*>(user)->grid);
}

void build_grid(alg_widget root, Orders& orders, bool edit) {
    label(root, {28, 20, 150, 36}, "销售订单", 23, ink, 700);
    label(root, {152, 25, 220, 30}, "2026 年 9 月", 14, muted);
    orders.summary = label(root, {28, 59, 560, 24}, "", 13, muted);
    orders.refresh_summary();

    auto action = [&](alg_rect rect, const char* text, alg_click_fn fn) {
        const auto button = alg_button_create(root, &rect, text);
        alg_widget_on_click(button, fn, &orders);
        alg_widget_set_style_number(button, ALG_STYLE_BORDER_RADIUS, 5, ALG_STYLE_ANY_STATE);
        alg_widget_set_style_color(button, ALG_STYLE_BACKGROUND, {231, 238, 250, 255}, 0);
        alg_widget_set_style_color(button, ALG_STYLE_TEXT_COLOR, blue, 0);
        return button;
    };
    action({826, 29, 78, 36}, "撤销", undo);
    action({914, 29, 78, 36}, "重做", redo);
    const auto change = action({1002, 29, 122, 36}, "修改状态", edit_status);
    alg_widget_set_style_color(change, ALG_STYLE_BACKGROUND, blue, 0);
    alg_widget_set_style_color(change, ALG_STYLE_TEXT_COLOR, white, 0);

    const alg_rect bounds{28, 98, 1096, 498};
    const auto grid = orders.grid = alg_widget_create_ex(root, ALGUI_CLASS_LIST_VIEW, &bounds);
    alg_widget_set_font_family(grid, font);
    alg_widget_set_font_size(grid, 14);
    alg_widget_set_style_color_all(grid, ALG_STYLE_BACKGROUND, white);
    alg_widget_set_style_color_all(grid, ALGUI_STYLE_LIST_HEADER_COLOR, {235, 241, 250, 255});
    alg_widget_set_style_color_all(grid, ALGUI_STYLE_LIST_HEADER_TEXT_COLOR, ink);
    alg_widget_set_style_color_all(grid, ALGUI_STYLE_LIST_STRIPE, {249, 251, 255, 255});
    alg_widget_set_style_color_all(grid, ALGUI_STYLE_LIST_LINE_COLOR, {225, 232, 242, 255});
    alg_widget_set_style_color_all(grid, ALGUI_STYLE_LIST_COL_LINE_COLOR, {231, 237, 246, 255});
    alg_widget_set_style_number(grid, ALGUI_STYLE_LIST_ROW_HEIGHT, 38, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(grid, ALGUI_STYLE_LIST_HEADER_HEIGHT, 40, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(grid, ALGUI_STYLE_LIST_SORT_ARROW_MODE, 1, ALG_STYLE_ANY_STATE);
    alg_widget_set_style_number(grid, ALG_STYLE_TEXT_ELLIPSIS, 1, ALG_STYLE_ANY_STATE);

    constexpr int flags = ALG_LIST_COL_SORTABLE | ALG_LIST_COL_RESIZABLE;
    const alg_list_column columns[] = {
        {"订单编号", 124, 100, ALG_ALIGN_LEFT, flags | ALG_LIST_COL_READONLY, ALG_LIST_CELL_TEXT},
        {"客户名称", 146, 90, ALG_ALIGN_LEFT, flags, ALG_LIST_CELL_TEXT},
        {"产品名称", 163, 90, ALG_ALIGN_CENTER, flags, ALG_LIST_CELL_TEXT},
        {"交付城市", 99, 70, ALG_ALIGN_CENTER, flags, ALG_LIST_CELL_TEXT},
        {"单价（元）", 122, 88, ALG_ALIGN_RIGHT, flags, ALG_LIST_CELL_TEXT},
        {"数量", 85, 60, ALG_ALIGN_RIGHT, flags, ALG_LIST_CELL_TEXT},
        {"订单状态", 118, 96, ALG_ALIGN_CENTER, flags, ALG_LIST_CELL_TEXT},
        {"交付备注", 235, 100, ALG_ALIGN_LEFT, ALG_LIST_COL_RESIZABLE, ALG_LIST_CELL_TEXT}
    };
    algui_list_view_set_column_defs(grid, columns, 8);

    alg_item_model model{};
    model.struct_size = sizeof(model);
    model.user = &orders;
    model.row_count = row_count;
    model.cell_text = cell_text;
    model.compare = compare;
    algui_list_view_set_model(grid, &model);
    algui_list_view_on_cell_edit(grid, commit, &orders);
    algui_list_view_on_cells_paste(grid, commit_block, &orders);
    algui_list_view_on_draw_cell(grid, draw_status, &orders);

    const char* choices[] = {"草稿", "待复核", "生产中", "已发货"};
    algui_list_view_set_column_editor(grid, 6, ALG_LIST_EDIT_CHOICE);
    algui_list_view_set_column_choices(grid, 6, choices, 4);
    algui_list_view_set_cell_mode(grid, 1);
    algui_list_view_set_tab_enter_edit(grid, 1);
    algui_list_view_set_fill_handle(grid, 1);
    algui_list_view_set_undo_enabled(grid, 1);
    algui_list_view_set_frozen_columns(grid, 2);
    algui_list_view_set_cell_tip(grid, algui_cell_tip_create(root));
    algui_list_view_set_sort(grid, 0, 1);
    alg_widget_set_focus(grid);
    if (edit) {
        algui_list_view_select_cell(grid, 4, 6);
        edit_status(0, &orders);
    } else algui_list_view_select_cell_range(grid, 2, 4, 5, 5, 0);

    label(root, {28, 604, 700, 30}, "双击编辑    Tab 下一格    Ctrl + Z 撤销", 12, muted);
    label(root, {800, 604, 324, 30}, "订单编号与客户名称已冻结", 12, muted, 400, ALG_ALIGN_RIGHT);
}

} // namespace

int main(int argc, char** argv) {
    const char* shot = nullptr;
    bool edit = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--shot") == 0 && i + 1 < argc) shot = argv[++i];
        else if (std::strcmp(argv[i], "--edit") == 0) edit = true;
        else {
            std::fprintf(stderr, "Usage: algui_data_grid [--edit] [--shot orders.png]\n");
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

    alg_window_desc desc{};
    desc.struct_size = sizeof(desc);
    desc.title_utf8 = "销售订单 · AlGUI";
    desc.width = 1152;
    desc.height = 646;
    const auto window = alg_window_create(engine, &desc);
    Orders orders;
    int result = 1;
    if (window) {
        alg_window_set_background_color(window, white);
        build_grid(alg_window_root(window), orders, edit);
        if (shot) result = alg_window_render_to_png(window, shot, desc.width, desc.height) ? 0 : 1;
        else {
            alg_window_show(window);
            result = alg_run(engine);
        }
        alg_window_destroy(window);
    }
    alg_engine_destroy(engine);
    return result;
}

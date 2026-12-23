// 单行、密码、只读和多行输入框，共用一个右键菜单。
#include <algui/algui_extras.h>
#include <cstdio>
#include <cstring>
#include <string>

namespace {
constexpr alg_color rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return alg_color{r, g, b, a};
}
constexpr alg_color kCardBg = rgba(0xFF, 0xFF, 0xFF);
constexpr alg_color kText = rgba(0x22, 0x26, 0x2B);
constexpr alg_color kLabel = rgba(0x49, 0x4F, 0x57);
constexpr alg_color kFieldBg = rgba(0xF7, 0xF8, 0xFA);

alg_widget g_primary = 0;
alg_widget g_blurred = 0;
// 每次弹出菜单时更新目标编辑框。
alg_widget g_ctx_menu = 0;
alg_widget g_ctx_target = 0;
int32_t g_ctx_copy = -1;
int32_t g_ctx_cut = -1;
int32_t g_ctx_paste = -1;
int32_t g_ctx_all = -1;

void ALG_CALL on_ctx_pick(alg_widget /*menu*/, int32_t id, void* /*user*/) {
    alg_widget t = g_ctx_target;
    if (t == 0) return;
    if (id == g_ctx_copy) {
        algui_edit_box_copy(t);
    } else if (id == g_ctx_cut) {
        algui_edit_box_cut(t);
    } else if (id == g_ctx_paste) {
        algui_edit_box_paste(t);
    } else if (id == g_ctx_all) {
        algui_edit_box_select_all(t);
    }
}

int32_t ALG_CALL on_ctx_menu(alg_widget box, float x, float y, void* /*user*/) {
    g_ctx_target = box;
    algui_menu_popup(g_ctx_menu, x, y);
    return 1;
}

void build_ctx_menu(alg_window win) {
    if (win == 0) return;
    const alg_rect holder{0.0f, 0.0f, 10.0f, 10.0f};
    g_ctx_menu = alg_widget_create_ex(alg_window_root(win), ALGUI_CLASS_MENU, &holder);
    if (g_ctx_menu == 0) return;
    g_ctx_copy = algui_menu_add_item(g_ctx_menu, -1, "复制", 0);
    g_ctx_cut = algui_menu_add_item(g_ctx_menu, -1, "剪切", 0);
    g_ctx_paste = algui_menu_add_item(g_ctx_menu, -1, "粘贴", 0);
    algui_menu_add_separator(g_ctx_menu, -1);
    g_ctx_all = algui_menu_add_item(g_ctx_menu, -1, "全选", 0);
    algui_menu_set_item_shortcut(g_ctx_menu, g_ctx_copy, "Ctrl+C");
    algui_menu_set_item_shortcut(g_ctx_menu, g_ctx_cut, "Ctrl+X");
    algui_menu_set_item_shortcut(g_ctx_menu, g_ctx_paste, "Ctrl+V");
    algui_menu_set_item_shortcut(g_ctx_menu, g_ctx_all, "Ctrl+A");
    algui_menu_on_pick(g_ctx_menu, &on_ctx_pick, nullptr);
}

constexpr const char* kMultiText = "wwwwwwwwww\nab\nwwwwwwwwww";

constexpr const char* kPasswordText = "example";

void build(alg_window win) {
    alg_widget card = alg_window_root(win);
    alg_window_set_background_color(win, kCardBg);

    const alg_rect title{20.0f, 12.0f, 600.0f, 24.0f};
    alg_label_create(card, &title, "文本编辑 · 拖动选择，按 Shift 扩展选区，右键打开菜单");

    const alg_color field_bg = kFieldBg;
    const alg_color field_border = rgba(0xC4, 0xCC, 0xD8);

    struct Row {
        float y;
        const char* label;
        const char* text;
        alg_widget* out;
    };
    const Row rows[3] = {
        {56.0f, "拖动选择 / Shift 扩展（深蓝 = 选中）", "选中这段文字，试试复制和粘贴", &g_primary},
        {116.0f, "在下方选中文字，再点击其他输入框", "焦点移开后保留选区", &g_blurred},
        {176.0f, "双击选词 / Ctrl+A 全选（按字符簇，中文与 emoji 都算一格）",
         "双击 hello world 选词；Ctrl+A 全选", nullptr},
    };
    for (int i = 0; i < 3; ++i) {
        const alg_rect label_rect{20.0f, rows[i].y, 600.0f, 20.0f};
        alg_widget lab = alg_label_create(card, &label_rect, rows[i].label);
        alg_widget_set_style_color_all(lab, ALG_STYLE_TEXT_COLOR, kLabel);

        const alg_rect field{20.0f, rows[i].y + 22.0f, 600.0f, 34.0f};
        alg_widget box = alg_widget_create_ex(card, ALGUI_CLASS_EDIT_BOX, &field);
        alg_widget_set_text(box, rows[i].text);
        alg_widget_set_style_color_all(box, ALG_STYLE_BACKGROUND, field_bg);
        alg_widget_set_style_color_all(box, ALG_STYLE_BORDER_COLOR, field_border);
        alg_widget_set_style_color_all(box, ALG_STYLE_TEXT_COLOR, kText);
        alg_widget_set_style_color_all(box, ALGUI_STYLE_SELECTION_TEXT_COLOR,
                                   rgba(0x0B, 0x2E, 0x5C));
        algui_edit_box_on_context_menu(box, &on_ctx_menu, nullptr);
        if (i == 1) {
            alg_widget_set_style_color_all(box, ALGUI_STYLE_CARET_COLOR, rgba(0x00, 0xB0, 0x40));
        }
        if (rows[i].out != nullptr) *rows[i].out = box;
    }

    const alg_rect ro_label{20.0f, 236.0f, 290.0f, 20.0f};
    alg_label_create(card, &ro_label, "只读文本仍可选中和复制");
    const alg_rect ro_rect{20.0f, 258.0f, 290.0f, 34.0f};
    alg_widget ro = alg_widget_create_ex(card, ALGUI_CLASS_EDIT_BOX, &ro_rect);
    alg_widget_set_text(ro, "只读文本也能选中");
    alg_widget_set_style_color_all(ro, ALG_STYLE_BACKGROUND, field_bg);
    alg_widget_set_style_color_all(ro, ALG_STYLE_BORDER_COLOR, field_border);
    alg_widget_set_style_color_all(ro, ALG_STYLE_TEXT_COLOR, kText);
    algui_edit_box_set_readonly(ro, 1);
    algui_edit_box_set_selection(ro, 0, 4);

    const alg_rect pw_label{330.0f, 236.0f, 290.0f, 20.0f};
    alg_label_create(card, &pw_label, "密码输入");
    const alg_rect pw_rect{330.0f, 258.0f, 290.0f, 34.0f};
    alg_widget pw = alg_widget_create_ex(card, ALGUI_CLASS_EDIT_BOX, &pw_rect);
    alg_widget_set_text(pw, kPasswordText);
    alg_widget_set_style_color_all(pw, ALG_STYLE_BACKGROUND, field_bg);
    alg_widget_set_style_color_all(pw, ALG_STYLE_BORDER_COLOR, field_border);
    alg_widget_set_style_color_all(pw, ALG_STYLE_TEXT_COLOR, kText);
    algui_edit_box_set_password(pw, 1);
    alg_widget_set_style_number(pw, ALGUI_STYLE_CARET_BLINK, 0.0f, ALG_STYLE_ANY_STATE);


    {
        const alg_rect ml_label{20.0f, 320.0f, 600.0f, 20.0f};
        alg_label_create(card, &ml_label,
                         "用上下方向键在长短行之间移动，观察光标如何记住原来的列");
        const alg_rect ml_rect{20.0f, 342.0f, 600.0f, 96.0f};
        alg_widget ml = alg_widget_create_ex(card, ALGUI_CLASS_EDIT_BOX, &ml_rect);
        alg_widget_set_text(ml, kMultiText);
        alg_widget_set_style_color_all(ml, ALG_STYLE_BACKGROUND, field_bg);
        alg_widget_set_style_color_all(ml, ALG_STYLE_BORDER_COLOR, field_border);
        alg_widget_set_style_color_all(ml, ALG_STYLE_TEXT_COLOR, kText);
        algui_edit_box_set_multiline(ml, 1);
        alg_widget_set_style_color_all(ml, ALGUI_STYLE_CARET_COLOR, rgba(0x00, 0xB0, 0x40));
        alg_widget_set_style_number(ml, ALGUI_STYLE_CARET_BLINK, 0.0f, ALG_STYLE_ANY_STATE);
    }

    {
        const alg_rect sc_label{20.0f, 454.0f, 600.0f, 20.0f};
        alg_label_create(card, &sc_label, "多行滚动 · 拖动滚动条，或将鼠标移入后滚动滚轮");
        const alg_rect sc_rect{20.0f, 476.0f, 600.0f, 140.0f};
        alg_widget sc = alg_widget_create_ex(card, ALGUI_CLASS_EDIT_BOX, &sc_rect);
        std::string many;
        for (int i = 0; i < 20; ++i) {
            char num[8];
            std::snprintf(num, sizeof(num), "L%02d ", i);
            many += num;
            many += "编辑框支持逐行滚动和拖动选择。";
            many += '\n';
        }
        alg_widget_set_text(sc, many.c_str());
        alg_widget_set_style_color_all(sc, ALG_STYLE_BACKGROUND, field_bg);
        alg_widget_set_style_color_all(sc, ALG_STYLE_BORDER_COLOR, field_border);
        alg_widget_set_style_color_all(sc, ALG_STYLE_TEXT_COLOR, kText);
        algui_edit_box_set_multiline(sc, 1);
        alg_widget_set_style_number(sc, ALGUI_STYLE_SCROLLBAR_MODE,
                                    static_cast<float>(ALGUI_SCROLLBAR_ALWAYS),
                                    ALG_STYLE_ANY_STATE);
        algui_edit_box_set_caret(sc, 0);
    }

    {
        const alg_rect tb_label{20.0f, 632.0f, 600.0f, 20.0f};
        alg_label_create(card, &tb_label,
                         "制表位（引擎 4em，与空格宽无关）：可直接点进去按 Tab 加制表符");
        const alg_rect tb_rect{20.0f, 654.0f, 600.0f, 76.0f};
        alg_widget tb = alg_widget_create_ex(card, ALGUI_CLASS_EDIT_BOX, &tb_rect);
        alg_widget_set_text(tb,
                            "a\tb\tc\n"
                            "ab\tcd\n"
                            "\tx\ty\tz");
        alg_widget_set_style_color_all(tb, ALG_STYLE_BACKGROUND, field_bg);
        alg_widget_set_style_color_all(tb, ALG_STYLE_BORDER_COLOR, field_border);
        alg_widget_set_style_color_all(tb, ALG_STYLE_TEXT_COLOR, kText);
        algui_edit_box_set_multiline(tb, 1);
        algui_edit_box_set_caret(tb, 0);
    }
}

} // namespace

int main(int argc, char** argv) {
    alg_engine_desc ed{};
    ed.struct_size = sizeof(ed);
    ed.default_font_size = 15.0f;
    alg_engine engine = alg_engine_create(&ed);
    if (engine == 0) {
        std::fprintf(stderr, "[edit] 引擎创建失败: %s\n", alg_last_error(0));
        return 1;
    }
    if (algui_extras_register(engine) <= 0) {
        std::fprintf(stderr, "[edit] 扩展控件注册失败: %s\n", alg_last_error(engine));
        alg_engine_destroy(engine);
        return 1;
    }

    alg_window_desc wd{};
    wd.struct_size = sizeof(wd);
    wd.title_utf8 = "AlGUI · 文本编辑";
    wd.width = 640;
    wd.height = 780;

    alg_window win = alg_window_create(engine, &wd);
    if (win == 0) {
        std::fprintf(stderr, "[edit] 窗口创建失败: %s\n", alg_last_error(engine));
        alg_engine_destroy(engine);
        return 1;
    }
    build_ctx_menu(win);
    build(win);
    if (g_blurred != 0) {
        alg_widget_set_style_color_all(g_blurred, ALGUI_STYLE_SELECTION_BLURRED_COLOR,
                                       rgba(0xF0, 0xE4, 0xCE));
        alg_widget_set_style_color_all(g_blurred, ALGUI_STYLE_SELECTION_BLURRED_TEXT_COLOR,
                                       rgba(0x5A, 0x3E, 0x14));
    }

    int result = 0;
    if (argc == 3 && std::strcmp(argv[1], "--shot") == 0) {
        algui_edit_box_set_selection(g_primary, 0, 6);
        algui_edit_box_focus(g_primary);
        result = alg_window_render_to_png(win, argv[2], 640, 780) == 1 ? 0 : 1;
    } else {
        alg_window_show(win);
        result = alg_run(engine);
    }
    alg_window_destroy(win);
    alg_engine_destroy(engine);
    return result;
}

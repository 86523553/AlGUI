#include <algui/algui.hpp>
#include <algui/algui_extras.h>

int main() {
    alg_engine_desc desc{};
    desc.struct_size = sizeof desc;
    algui::Engine engine(desc);
    if (!engine.valid() || algui_extras_register(engine.handle()) <= 0) return 1;
    auto window = engine.window("Table", 400, 240);
    const alg_rect bounds{8, 8, 360, 180};
    auto list = alg_widget_create_ex(window.root().handle(), ALGUI_CLASS_LIST_VIEW, &bounds);
    if (!list) return 2;
    const float widths[]{160, 0};
    const char* titles[]{"Item", "Qty"};
    const char* row[]{"Sample", "2"};
    algui_list_view_set_columns(list, widths, titles, 2);
    algui_list_view_add_row(list, row, 2);
    alg_rect first{};
    return algui_list_view_row_rect(list, 0, &first) && first.h > 0 ? 0 : 3;
}
